#pragma once
#include "flight.hpp"
#include <cmath>

namespace woj::mission {
struct SceneView {Vec3 eye; double yaw,pitch,roll;};

inline steering::Matrix player_sight_basis(const Flight& f,const SteeringTables& tables) {
    switch(f.inventory.vehicle) {
    case PlayerVehicle::venom:if(f.venom_started)return f.venom_basis;break;
    case PlayerVehicle::raptor:if(f.raptor.started)return f.raptor.head(tables,f.raptor.body(tables));break;
    case PlayerVehicle::rhino:if(f.rhino.started)return f.rhino.body(tables);break;
    case PlayerVehicle::corsair:if(f.corsair.started)return f.corsair.basis;break;
    default:break;
    }
    constexpr double to_angle=65536./6.283185307179586;
    return steering::body_matrix(tables,std::lround(-f.roll*to_angle),std::lround(-f.pitch*to_angle),
                                 std::lround(f.yaw*to_angle));
}
inline Vec3 view_axis_offset(Vec3 origin,double yaw,double pitch,double roll,Vec3 offset) {
    const double sy=std::sin(yaw),cy=std::cos(yaw),sp=std::sin(pitch),cp=std::cos(pitch);
    const double sr=std::sin(roll),cr=std::cos(roll);
    return {origin.x+(cy*cr+sy*sp*sr)*offset.x+(cy*sr-sy*sp*cr)*offset.y+sy*cp*offset.z,
            origin.y-cp*sr*offset.x+cp*cr*offset.y+sp*offset.z,
            origin.z+(-sy*cr+cy*sp*sr)*offset.x+(-sy*sr-cy*sp*cr)*offset.y+cy*cp*offset.z};
}

// The fly-by camera stays at its entry point until the vehicle leaves its range.
inline void place_flyby(Flight& f,const SteeringTables& tables,bool entering) {
    constexpr double raw=256./1040;
    const steering::Vector velocity{int(std::lround(f.velocity.x*raw)),int(std::lround(f.velocity.y*raw)),
                                    int(std::lround(f.velocity.z*raw))};
    const bool use_body=entering ? 2*velocity[0]+velocity[1]<500 :
                                   std::abs(velocity[0]+velocity[1]+velocity[2])<100;
    const auto basis=!use_body?steering::direction_basis(tables,velocity):
                     f.inventory.vehicle==PlayerVehicle::raptor && f.raptor.started?f.raptor.body(tables):
                     player_sight_basis(f,tables);
    const int ahead=entering?35000:70000;
    auto offset=[&](int i) {
        return ((basis[6+i]*ahead)>>14)+((basis[i]*-6000)>>14)+((basis[3+i]*3000)>>14);
    };
    f.flyby_eye={std::lround(f.position.x)+double(offset(0)),std::lround(f.position.y)+double(offset(1)),
                 std::lround(f.position.z)+double(offset(2))};
}

inline void cycle_player_view(Flight& f,const SteeringTables& tables) {
    if(f.view_mode==2 && f.cockpit_visible) {f.cockpit_visible=false;return;}
    f.view_mode=f.view_mode==2?5:f.view_mode==5?1:2;
    f.cockpit_visible=f.view_mode==2;
    const bool raptor=f.inventory.vehicle==PlayerVehicle::raptor,rhino=f.inventory.vehicle==PlayerVehicle::rhino;
    // GAMERAPT snaps all three camera modes. The other controllers snap
    // mode 2 only and let MAING ease their chase distance, height and tilt.
    if(raptor || f.view_mode==2) {
        f.camera_height=f.view_mode==1?1000:f.view_mode==5?0:rhino?1200:200;
        f.camera_distance=f.view_mode==1?10000:rhino?500:0;
        f.camera_tilt=f.view_mode==1?2048:0;
        f.camera_eased_distance=0;
    }
    if(f.view_mode==5)place_flyby(f,tables,true);
}

// MAING 80087f1c, 80088168 and 80088d20. The controller sets goals.
// The view follows those, then applies another filter to the eye distance.
inline void ease_chase_view(Flight& f,int distance,int height,int tilt) {
    auto ease=[](int value,int goal) {return std::abs(value-goal)<51?goal:value-(value-goal)/8;};
    f.camera_distance=ease(f.camera_distance,distance);
    f.camera_height=ease(f.camera_height,height);
    f.camera_tilt=ease(f.camera_tilt,tilt);
}
inline void ease_eye_distance(Flight& f) {
    const int delta=f.camera_distance-f.camera_eased_distance;
    f.camera_eased_distance=std::abs(delta)<5?f.camera_distance:(f.camera_distance+f.camera_eased_distance)/2;
}

inline void advance_player_view(Flight& f,const SteeringTables& tables) {
    if(f.view_mode==5) {
        const auto pos=f.position,eye=f.flyby_eye;
        if(std::abs(pos.x-eye.x)+std::abs(pos.y-eye.y)+std::abs(pos.z-eye.z)>140000)place_flyby(f,tables,false);
        return;
    }
    if(f.view_mode==1) {
        const bool space=f.inventory.vehicle==PlayerVehicle::corsair,rhino=f.inventory.vehicle==PlayerVehicle::rhino;
        ease_chase_view(f,space?20000:10000,space?4000:rhino?3500:1000,space?1000:2048);
    }
    ease_eye_distance(f);
}

// MAING rotates the active camera around its own up axis and then its right
// axis. A banked chase camera therefore keeps its right axis through the tilt.
inline void rotate_camera_axes(double& yaw,double& pitch,double& roll,double local_yaw,double local_pitch) {
    if(local_yaw==0 && local_pitch==0)return;
    // Original rotations drop four angle bits before the Q12 sine lookup.
    constexpr double unit=6.283185307179586/65536;
    auto phase=[&](double radians) {
        return (static_cast<unsigned>(std::lround(radians/unit)) & 0xfff0u)*unit;
    };
    auto q12=[](double value) {return std::lround(value*4096)/4096.;};
    const double y=phase(local_yaw),p=phase(-local_pitch);
    const double cy=q12(std::cos(y)),sy=q12(std::sin(y));
    const double cp=q12(std::cos(p)),sp=-q12(std::sin(p));
    const auto right=view_axis_offset({},yaw,pitch,roll,{cy,0,-sy});
    const auto up=view_axis_offset({},yaw,pitch,roll,{-sy*sp,cp,-cy*sp});
    const auto nose=view_axis_offset({},yaw,pitch,roll,{sy*cp,sp,cy*cp});
    yaw=std::atan2(nose.x,nose.z);
    pitch=std::atan2(nose.y,std::hypot(nose.x,nose.z));
    roll=std::atan2(-right.y,up.y);
}

// MAING 80087a6c/8008823c. Positive native pitch looks up.
// `view_mode` >= 0 draws another view for the demo spectator (docs/DEBUG-TOOLS.md).
inline SceneView player_camera(const Flight& f,bool external,double shake_yaw=0,double shake_pitch=0,int view_mode=-1) {
    const int mode=view_mode>=0?view_mode:f.view_mode;
    const auto vehicle=f.inventory.vehicle;
    auto eye=f.position;
    double yaw=f.yaw,pitch=f.pitch,roll=f.roll;
    constexpr double angle=6.283185307179586/65536;
    if(external && mode==5) {
        const auto from=f.flyby_eye;
        const double dx=eye.x-from.x,dy=eye.y-from.y,dz=eye.z-from.z;
        return {from,std::atan2(dx,dz),std::atan2(dy,std::hypot(dx,dz)),0};
    }
    if(external) {
        const bool raptor=vehicle==PlayerVehicle::raptor,rhino=vehicle==PlayerVehicle::rhino;
        const bool space=vehicle==PlayerVehicle::corsair;
        if(raptor && f.raptor.started) {
            const auto& m=f.raptor;
            yaw=m.heading*angle;pitch=-m.hover_pitch*angle;
            roll=-(m.mode==1 || m.mode==2 || m.mode==10?m.bank:m.hover_roll)*angle;
        }
        if(rhino && f.rhino.started) {yaw=f.rhino.heading*angle;pitch=roll=0;}
        const bool opening=mode==1 && f.entry_orbit>=0;
        int tilt=mode==1?f.camera_tilt:space?1000:2048;
        if(raptor && !opening)tilt=f.raptor.aim<=0?f.raptor.aim*6/7:f.raptor.aim+f.raptor.aim/3;
        rotate_camera_axes(yaw,pitch,roll,shake_yaw+(opening?f.entry_orbit*angle:0),shake_pitch-tilt*angle);
        const double height=mode==1?f.camera_height:space?4000:rhino?3500:1000;
        double distance=mode==1?(space?f.camera_distance:f.camera_eased_distance):space?20000:10000;
        if(raptor && !opening && f.raptor.aim<0) {distance=std::max(0,10000+f.raptor.aim/4);eye.y+=-f.raptor.aim/4;}
        if(space)eye=view_axis_offset(eye,yaw,pitch,roll,{0,height,-distance});
        else {
            eye.y+=height;
            eye=view_axis_offset(eye,yaw,pitch,roll,{0,0,-distance});
        }
        return {eye,yaw,pitch,roll};
    }
    switch(vehicle) {
    case PlayerVehicle::corsair:break;
    case PlayerVehicle::rhino:
        eye.y+=1200;eye=view_axis_offset(eye,yaw,pitch,roll,{0,0,-double(f.camera_eased_distance)});break;
    case PlayerVehicle::raptor:
        eye.x+=f.raptor_head_offset.x;eye.y+=f.raptor_head_offset.y+200;eye.z+=f.raptor_head_offset.z;
        eye=view_axis_offset(eye,yaw,pitch,roll,{0,1210,732});break;
    default:eye.y+=200;
    }
    rotate_camera_axes(yaw,pitch,roll,shake_yaw,shake_pitch);
    return {eye,yaw,pitch,roll};
}
}
