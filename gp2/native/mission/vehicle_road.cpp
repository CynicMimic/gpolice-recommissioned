#include "vehicle_road.hpp"

#include <algorithm>
#include <cstdlib>

namespace woj::mission {
namespace {
using V=steering::Vector;
int direction(int v) {return (v>0)-(v<0);}
int toward(int n,int target,int step) {return n+std::clamp(target-n,-step,step);}
V transform(const steering::Matrix& m,V v,bool world) {
    V out{};
    for(int i=0;i<3;++i)
        for(int j=0;j<3;++j)out[i]+=(v[j]*m[world?3*j+i:3*i+j])>>14;
    return out;
}

void contact(RhinoMotion& r,const SteeringTables& t,const std::array<RoadProbe,3>& probes) {
    int types[3]{},offsets[3]{};
    int last=r.clearance;
    for (int i=0;i<3;++i) {
        if(probes[i].hit) {
            const int diff=probes[i].distance-650;
            last=std::abs(diff);
            types[i]=diff<0?0:diff==0?1:diff<500?2:3;
        }
        offsets[i]=last;
    }
    if(types[0]==3 && types[1]==3 && types[2]==3) {
        r.ground=3;r.clearance=(offsets[0]+offsets[1]+offsets[2])/3;
    } else if(types[2]==types[0]) {
        r.ground=types[2];r.clearance=(offsets[0]+offsets[2])/2;
    } else {
        r.ground=types[1];r.clearance=types[1]==types[2]?(offsets[1]+offsets[2])/2:offsets[1];
    }
    if(!probes[0].hit || !probes[2].hit) {
        r.surface_roll=toward(r.surface_roll,0,200);r.surface_pitch=toward(r.surface_pitch,0,200);
        return;
    }
    const auto inv=steering::heading_matrix(t,-r.heading);
    V normal{};
    for(int i=0;i<3;++i) {
        for(int mount:{0,2}) {
            const auto& n=probes[mount].normal;
            normal[i]+=(n[0]*inv[i]+n[1]*inv[i+3]+n[2]*inv[i+6])>>14;
        }
        normal[i]/=2;
    }
    r.surface_roll=toward(r.surface_roll,std::int16_t(t.polar(normal[1],-normal[0]).angle),100);
    r.surface_pitch=toward(r.surface_pitch,std::int16_t(t.polar(normal[1],normal[2]).angle),100);
}

void update_pedals(RhinoMotion& r,unsigned pad) {
    if(pad&0x100) {
        if(r.mode!=3)r.mode=r.mode==2?3:r.clock-r.forward_release<300?2:1;
    } else if(r.previous_pad&0x100)r.forward_release=r.clock;
    if(r.boost) {
        if(!(pad&0x100) || r.clock-r.boost_press>6000) {
            r.boost=false;r.boost_count=0;r.boost_end=r.clock;
        }
    } else if(r.forward/150>=70 && r.clock-r.boost_end>10000) {
        if(!(pad&0x100)) {
            if(r.previous_pad&0x100)r.boost_press=r.clock;
        } else if(r.clock-r.boost_press<300) {
            r.boost_press-=300;r.reverse_release=r.clock;++r.boost_count;
        } else if(r.clock-r.reverse_release>300)r.boost_count=0;
        if(r.boost_count==2) {r.boost=true;r.boost_press=r.clock;}
    } else r.boost_count=0;
    if((pad&0x20) && !(pad&0x100)) {
        if(r.mode!=6)r.mode=r.mode==5?6:r.clock-r.reverse_release<300?5:4;
    } else if(r.previous_pad&0x20)r.reverse_release=r.clock;
    if(!(pad&0x120))r.mode=9;
    switch(r.mode) {
    case 1:r.throttle+=15;break;
    case 2:case 3:r.throttle+=45;break;
    case 4:r.throttle-=15;break;
    case 5:case 6:r.throttle-=45;break;
    case 9:r.throttle=r.throttle*95/100;break;
    }
    r.throttle=std::clamp(r.throttle,-1000,1000);
    if(pad&1)r.steer-=30;
    else if(pad&2)r.steer+=30;
    else r.steer=r.steer*80/100;
    r.steer=std::clamp(r.steer,-1000,1000);
}
}

RhinoMotion::Matrix RhinoMotion::body(const SteeringTables& t) const {
    return steering::body_matrix(t,ground==3?air_roll:surface_roll+body_roll,
                                    ground==3?air_pitch:surface_pitch+body_pitch,heading);
}

void RhinoMotion::update(const SteeringTables& t,unsigned pad,int dt,const std::array<RoadProbe,3>& probes) {
    clock+=dt;
    contact(*this,t,probes);
    // GAME.BIN 80122aa4: latch the skid on brake application, using the
    // incoming signed speed. Rolling below 2400 cuts a held skid short.
    if(std::abs(forward)<2400)skid_state=0;
    if(brake) {
        if(!(pad&0x4c))brake=skid_state=0;
    } else if(pad&0x4c) {
        if(forward>0)brake=1;
        else if(forward<0 && ground!=3)brake=2;
        if(ground!=3) {
            if(forward>6000 || forward< -2500)skid_state=1;
            else if(forward>4000 || forward< -1666)skid_state=2;
        }
    }
    // 8012378c plays SKIDHIT at counter 0, 9, 19, ... for this skid.
    skid_pitch=0;
    if(!skid_state)skid_fields=0;
    else {
        if(skid_fields==0 || skid_fields%10==9)
            skid_pitch=skid_state==2 ? 256 : 346+steering::next_random(skid_seed)%20;
        ++skid_fields;
    }
    const int previous_delta=forward-previous_forward;
    if(ground==3) {
        if(up<0)air_pitch=std::clamp(toward(air_pitch,std::int16_t((previous_up-up)*32),150),-12700,12700);
    } else {
        if(dt)weight=previous_delta/dt;
        body_pitch=std::clamp(toward(body_pitch,std::int16_t(-6*previous_delta),20),-250,910);
        body_roll=std::clamp(toward(body_roll,std::int16_t(7*(side-previous_side)),20),-910,910);
    }
    int slope=ground==3?air_pitch:surface_pitch;
    if(ground!=3 && slope) {
        const auto angle=std::uint16_t(slope);
        slope=std::int16_t(slope+((angle<16384 || angle>49152) && forward>=0?-5000:5000));
    }
    const Matrix frame=steering::body_matrix(t,surface_roll,slope,heading);
    V local=transform(frame,velocity,false);
    for(int& v:local)if(std::abs(v)<10)v=0;
    const int speed=steering::length(t,local);
    update_pedals(*this,pad);
    int traction=0;
    if(throttle>0) {
        const int power=speed<=12000?11000-speed*10800/12000:200;
        traction=power*(boost?2:1)*throttle/1000;
    } else if(throttle<0) {
        const int power=-4000-local[2]*3900/(local[2]<=0?5000:12000);
        traction=-power*throttle/1000;
    }
    if(brake==1 && local[2]>0)traction-=6000;
    if(brake==2 && local[2]<0)traction+=6000;
    const int wheel_target=steer*8192/1000;
    if(std::abs(wheel_target)<=std::abs(wheel) || (wheel_target<0)!=(wheel<0))wheel=wheel_target;
    else wheel=toward(wheel,wheel_target,front_grip>=1&&front_grip<80?0:dt*8192/270);
    int drag_z=direction(local[2])*(local[2]*local[2]>>3)/65536;
    if(boost)drag_z/=100;
    const int drag_x=direction(local[0])*(local[0]*local[0]>>2)/8192;
    if(ground==3)front_grip=rear_grip=0;
    else {
        const int transfer=weight*260000/550;
        front_grip=((std::max(0,13750-transfer)*80/100)>>3)*(16384-std::abs(wheel>>2))/16384;
        rear_grip=((transfer+11250)*80/100)>>3;
        if(!boost){front_grip-=speed>>4;rear_grip-=speed>>7;}
    }
    if(!front_grip)front_grip=100;
    if(!rear_grip)rear_grip=100;
    const int steer_force=ground==3 || front_grip<1?0:(wheel*70/100*local[2])>>14;
    if(ground==3)traction=0;
    if(rear_grip<1 || (std::abs(traction)>8000 && std::abs(local[2])<500))traction/=20;
    else if(rear_grip<281)traction=rear_grip*traction/281;
    force=traction;
    local[2]+=(traction-drag_z)*dt/(boost?31:500);
    if(boost)local[2]=std::min(local[2],19650);
    else if(local[2]>forward)local[2]=std::min(local[2],10650);
    const int grip=(front_grip+rear_grip)*140/100;
    int lateral=0;
    if(local[0])lateral=steer_force-direction(local[0])*grip;
    else if(std::abs(steer_force)>=grip)lateral=steer_force-direction(steer_force)*grip;
    const int new_side=local[0]+(lateral-drag_x)*dt/500;
    local[0]=!steer_force&&std::abs(local[0])<std::abs(new_side)?0:new_side;
    const int shift=local[2]<0?12:7, shared=(front_grip+rear_grip)>>shift;
    int steering_force=0;
    if(turn_rate<0 || (!turn_rate && steer_force<0 && std::abs(steer_force)>=shared))steering_force=steer_force+shared;
    else if(turn_rate>0 || (!turn_rate && std::abs(steer_force)>=shared))steering_force=steer_force-((front_grip-rear_grip)>>shift);
    const int rate=turn_rate/500;
    steering_force-=direction(turn_rate)*((rate*rate>>4)/10);
    const int next=turn_rate+steering_force*85/100*dt;
    turn_rate=turn_rate && !steer_force && std::abs(next)>std::abs(turn_rate)?0:next*95/100;
    heading=std::int16_t(heading+(turn_rate/500)*dt/25);
    if(std::abs(turn_rate)<500)turn_rate=0;
    if(drag_x)local[0]-=direction(local[0])*10;
    if(drag_z)local[2]-=direction(local[2])*2;
    local[0]-=direction(local[0])*5;
    previous_forward=forward;previous_side=side;previous_up=up;
    forward=local[2];side=local[0];
    velocity=transform(frame,local,true);
    if(ground==1)velocity[1]=0;
    else if(ground==0)velocity[1]=clearance*9;
    else if(ground==2)velocity[1]=-clearance*9;
    else velocity[1]-=dt*16;
    up=velocity[1];previous_pad=pad;
    wheel_spin=std::int16_t(wheel_spin+forward);
    if(ground!=3) {
        air_roll=std::int16_t(body_roll+surface_roll);
        air_pitch=std::int16_t(body_pitch+surface_pitch);
    }
}
}
