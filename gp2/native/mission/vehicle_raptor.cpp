#include "vehicle_raptor.hpp"

#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace woj::mission {

void RaptorMotion::advance_gait(const SteeringTables& t,bool run,bool reverse,int now) {
    if(!t.raptor_gait.loaded) throw std::runtime_error("Missing original Raptor root-motion tracks");
    const auto& keys=t.raptor_gait.roots[run];
    auto& track=tracks[run];
    const bool backwards=!run && reverse;
    if(!track.frame_clock)track.frame_clock=now;
    const int passed=now-track.frame_clock;
    const int step=passed/30;
    const int fraction=passed%30;
    track.frame_clock=now-fraction;
    track.frame+=backwards?-step:step;
    if(track.frame>29)track.frame=0;
    if(track.frame<0)track.frame=29;
    frame=track.frame;
    const auto& a=keys[frame];
    V b{};
    const auto& next=keys[(frame+(backwards?29:1))%30];
    std::copy(next.begin(),next.end(),b.begin());
    if(backwards) {
        if(frame==0){b[2]=-131;flags=1;}
        if(frame==29 && flags){flags=0;root[2]+=8020;}
    } else {
        if(frame==29) {b[2]=run?23445:8158;flags|=1;}
        if(frame==0 && (flags&1)) {flags&=~1;root[2]-=run?22562:8023;}
    }
    for(int i=0;i<3;++i) {
        const int current=a[i]+(b[i]-a[i])*fraction/30;
        if(run && i==2 && (flags&2)) {root[i]=current-400;flags&=~2;}
        stride[i]=current-root[i];
        root[i]=current;
    }
    if(!npc) {
        // GAMERAPT 80113df0 / 8011499c update the cockpit's head node
        // from the movement track, independently of the external leg sequence.
        int x=root[0],y=(root[1]-(run?3468:3240))*gait_scale/1177;
        if(run) {
            if(gait_scale!=1177)y+=64*gait_scale/1177-64;
        } else {
            x=x*std::max(512,gait_scale)/1177;
        }
        y-=leg_height;
        if(!run && forward_command>3000) {
            const auto& other=t.raptor_gait.roots[1];
            const auto& start=other[frame];
            const auto& end=other[(frame+1)%30];
            const int walk=3994-forward_command, running=1000-walk;
            const int rx=start[0]+(end[0]-start[0])*fraction/30;
            const int ry=start[1]+(end[1]-start[1])*fraction/30-3468;
            x=x*walk/1000+rx*running/1000;
            y=y*walk/1000+ry*running/1000;
        }
        cockpit_x=x;cockpit_height=y;
        if(draw_cockpit) {
            const int tilt=int(t.polar(run?2396:996,2*std::abs(x)).angle)&~15;
            cockpit_bank=x<0?-tilt:tilt;
        }
    }
    if(npc) {
        if(npc_period!=16 && ((!reverse && stride[2]<0) || stride[2]>npc_period*600/32))stride[2]=npc_period*428/32;
        if(stride[2]<-2000)stride[2]=0;
        if(stride[1]<-500)stride[1]=0;
        if(stride[1]>1000)stride={};
    } else if(!run && stride[2]>1000)stride[2]=240;
}

void RaptorMotion::steer(unsigned pad,int dt,int clearance) {
    const int turn=(pad&2)?1:(pad&1)?-1:0;
    const int old_rate=turn_rate;
    if(turn) {
        if(!(prior_pad&(turn>0?2:1)))turn_start=clock;
        turn_rate=turn*(4+28*std::min(clock-turn_start,1024)/1024*dt);
    } else {
        turn_rate-=turn_rate/8;
        if(std::abs(turn_rate)<=8)turn_rate=0;
    }
    turn_rate=std::clamp(turn_rate,old_rate-28,old_rate+28);
    if(mode>=3 && mode<=9)bank=0;
    else if(turn) {
        if(turn*bank>0)bank-=turn*112;
        bank=std::clamp(bank-turn*112,-4096,4096);
    } else bank-=bank/16;
    if(clearance<3240+5000)bank-=bank/8;
    heading=std::int16_t(heading+turn_rate);
    const int look=(pad&0x400)?1:(pad&0x1000)?-1:0;
    if(look) {
        if(!(prior_pad&(look>0?0x400:0x1000)))aim_start=clock;
        aim_rate=look*std::min(384,2*(clock-aim_start));
    } else {
        aim_rate-=aim_rate/4;
        if(std::abs(aim_rate)<=3)aim_rate=0;
    }
    const int next_aim=aim+aim_rate;
    servo_restart=look && look!=servo_command;
    if(servo_restart)servo_pitch=256+look*int(steering::next_random(servo_random)%10);
    if((!look && !aim_rate) || next_aim < -10012 || next_aim > 9102)servo_pitch=0;
    servo_command=look;
    aim=std::clamp(next_aim,-10012,9102);
}

void RaptorMotion::wall_impact(const SteeringTables& t,const V& reflected) {
    // GAMERAPT 80121314..135c writes the reflected world axes directly
    // into the next step and clears both drive commands.
    forward=reflected[2];
    side=reflected[0];
    speed=t.root(squares32(forward,side));
    forward_command=side_command=0;
}

void RaptorMotion::follow(const SteeringTables& t,const V& delta) {
    // GAMERAPP 801240c4..801243d0. Delta is target minus head in
    // 32-unit steps. The final snap uses the signed angles after the step.
    auto approach=[](int value,int goal) {
        const int d=goal-value;
        if(d< -32768 || (d>0 && d<32768))value=std::int16_t(value+384);
        if(d>32768 || (d<0 && d> -32768))value=std::int16_t(value-384);
        return std::abs(value-goal)<384?goal:value;
    };
    const auto x=unsigned(delta[0]),z=unsigned(delta[2]);
    const int horizontal=int(t.root(x*x+z*z));
    const int elevation=t.polar(horizontal,-delta[1]).angle;
    // Preserve the two exact-axis branches at 80124318..80124340.
    const int bearing=!z?-32768:!x?-16384:t.polar(delta[2],delta[0]).angle;
    aim=std::max(approach(aim,elevation),-10012);
    heading=approach(heading,bearing);
    servo_restart=false;
    if(aim==-10012)servo_pitch=0;
}

void RaptorMotion::jets(unsigned pad,bool tracking) {
    const int look=(pad&0x400)?1:(pad&0x1000)?-1:0;
    if(mode==2)jet_angle=std::max(-16384,jet_angle-1024);
    else if(jet_angle)jet_angle=std::min(16384,jet_angle+1024);
    if(mode==2) {
        if(!tracking)hover_pitch=std::clamp(hover_pitch+80*look,-4551,3641);
        if(side_mode==3) {
            hover_roll-=hover_roll/16;
            if(std::abs(hover_roll)<=16)hover_roll=0;
        } else hover_roll=std::clamp(hover_roll+(side_mode==1?-256:256),-4096,4096);
    } else {
        if(!tracking && mode!=10)hover_pitch=0;
        hover_roll=0;
    }
}
}

namespace woj::mission {
namespace {
constexpr int walk_limit=3994,run_limit=6346;
int raptor_decay(int value,int divisor,int deadzone) {
    value-=value/divisor;
    return std::abs(value)<deadzone?0:value;
}
using V=steering::Vector;
V local_vector(const steering::Matrix& m,V v,bool world) {
    V out{};
    for(int i=0;i<3;++i)for(int j=0;j<3;++j)out[i]+=(v[j]*m[world?j*3+i:i*3+j])>>14;
    return out;
}
}

void RaptorMotion::command(unsigned pad,int dt,int clearance,bool landing_platform) {
    clock+=dt;
    if(clearance>=0)ground_clearance=clearance;
    contact=landing_platform || clearance<0 || clearance<=3740;
    if(!(pad&0x40)) {
        if(!(prior_pad&0x40)){jump_start=clock;jump_latch=1;}
        if(mode==1 || mode==2){mode=10;jet_state=16;jet_frames=0;}
    } else if(mode==10) {
        mode=2;jump_latch=2;
    } else if(mode==2) {
        if(jump_latch==1){mode=10;jump_latch=2;}
    } else if(clock-jump_start<1024) {
        jet_charge=40000-(clock-jump_start)*40000/1024;
        if(jet_state!=8 && jet_state!=128)jet_state=64;
        mode=1;jump_latch=2;
    } else {
        if((mode<3 || mode>8) && !contact)mode=10;
        jet_charge=0;jump_latch=2;
    }
    landing_sound=landing_contact(mode,contact_phase,contact);
    if(landing_sound) {mode=5;jet_state=4;}
    if(mode!=1 && mode!=2 && mode!=10) {
        if(!contact && contact_phase==4)mode=10;
        else {
            if(pad&0x100) {
                if(forward_command>walk_limit)mode=4;
                if(mode!=4 && mode!=7) {
                    if(clock-forward_release<300)mode=6;
                    else if(mode!=6)mode=5;
                }
            } else if(prior_pad&0x100)forward_release=clock;
            if((pad&0x20) && !(pad&0x100))mode=8;
            if(!(pad&0x120)) {
                if(!turn_in_place)mode=9;
                else if(!turn_rate)turn_in_place=0;
            } else turn_in_place=0;
        }
    }
    previous_side_mode=side_mode;
    side_mode=(pad&12)==8?1:(pad&12)==4?2:3;
    switch(mode) {
    case 4:forward_command=std::min(run_limit,forward_command+64);break;
    case 5:case 6: {
        const int inc=mode==5?128:256;
        forward_command=std::min(walk_limit,forward_command+inc*(forward_command<0?2:1));
        break;
    }
    case 7:forward_command=std::min(run_limit,forward_command+128);break;
    case 8:forward_command=std::max(-walk_limit,forward_command-(forward_command>0?256:128));break;
    case 9:forward_command=0;break;
    }
    if(mode!=1) {
        if(side_mode==1)side_command=std::min(walk_limit,(previous_side_mode==2?0:side_command)+128);
        if(side_mode==2)side_command=std::max(-walk_limit,(previous_side_mode==1?0:side_command)-128);
        if(side_mode==3)side_command=0;
    }
    contact_phase=mode==1?3:contact?(forward_command>4?1:2):(velocity[1]<0?4:3);
}

void RaptorMotion::move(const SteeringTables& t,int dt,const steering::Matrix& previous) {
    V local=local_vector(previous,velocity,false);
    if(!direction_mode)movement_direction=std::uint16_t(t.polar(forward,side).angle);
    if(direction_mode) {
        const auto direction=unsigned(movement_direction);
        side_mode=direction-1<0x7fffu?1:direction-0x8001<0x7ffeu?2:3;
        if(direction-0x4001<0x7fffu) {if(speed>200)mode=8;}
        else if(direction-0xc001>=0x3fffu && direction>0x3fff)mode=9;
        else if(speed>200)mode=5;
    }
    if(contact_phase==1 || contact_phase==2) {
        const int speed_angle=movement_direction;
        movement_direction=speed_angle;
        const int amplitude=raptor_stride_speed(stride[2],gait_scale,dt);
        int magnitude=amplitude;
        if(speed_angle) {
            const int projection=std::abs(local[0])<std::abs(local[2])?t.cosine(speed_angle):t.sine(speed_angle);
            magnitude=std::abs(product32(amplitude,projection)/16384);
        }
        int surge=0,lateral=0;
        if(mode==4 || mode==7) {
            surge=product32(amplitude,t.cosine(speed_angle))/16384;
            if(forward_command<run_limit && !surge)surge=forward_command;
            else if(forward_command>0 && surge<0)surge=-surge;
        } else if(mode==5 || mode==6) {
            surge=direction_mode?(speed_angle<16384 || speed_angle>49152?std::abs(product32(amplitude,t.cosine(speed_angle))/16384):0):magnitude;
            if(!direction_mode && forward_command<walk_limit)surge=std::min(surge,forward_command);
        } else if(mode==8) {
            const int reverse=direction_mode?(unsigned(speed_angle)-0x4001<0x7fffu?std::abs(product32(amplitude,t.cosine(speed_angle))/16384):0):magnitude;
            surge=forward_command<0?-reverse:reverse;
            if(!surge && forward_command>-walk_limit)surge=forward_command;
            if(!direction_mode && std::abs(forward_command)<walk_limit && std::abs(forward_command)<std::abs(surge))surge=forward_command;
        }
        if(side_mode!=3) {
            const int sideways=direction_mode?std::abs(product32(amplitude,t.sine(speed_angle))/16384):magnitude;
            lateral=side_mode==1?sideways:-sideways;
            if(!direction_mode) {
                if(side_mode==1 && side_command<walk_limit)lateral=std::min(lateral,side_command);
                if(side_mode==2 && side_command>-walk_limit)lateral=std::max(lateral,side_command);
            }
        }
        desired_speed=std::min(walk_limit,std::max(std::abs(forward_command),std::abs(side_command)));
        if(!surge) {
            surge=raptor_decay(forward,32,200);
            forward_command=std::clamp(surge,-walk_limit,run_limit);
            if(desired_speed<50)desired_speed=std::abs(local[2]);
        }
        if(!lateral) {
            const int side_command_before=side_command;
            lateral=raptor_decay(side,32,200);
            side_command=std::clamp(lateral,-walk_limit,walk_limit);
            if(desired_speed<50 && side_command_before==0)desired_speed=std::abs(local[0]);
        }
        int vertical=speed<200?0:std::min(3000,int(std::int16_t((3240-ground_clearance)*16)));
        local={lateral,vertical,surge};
        if(turn_in_place) {gait_scale=147;forward_command=walk_limit/10;}
        else gait_scale=std::min(1177,std::abs(desired_speed)*1177/walk_limit);
        if(forward_command>walk_limit && std::abs(side_command)>50)gait_scale=1177-std::abs(side_command)*560/walk_limit;
        velocity=local_vector(previous,local,true);
    } else {
        if(side_mode==3)local[0]=raptor_decay(local[0],16,17);
        int target=side_mode==1?1997:side_mode==2?-1997:0;
        if(mode==1) {
            local[1]=jet_charge;
            if(std::abs(local[2])<std::abs(forward_command))local[2]=forward_command;
            if(std::abs(local[2])>run_limit)local[2]=run_limit;
            if(std::abs(local[0])<std::abs(side_command))local[0]=side_command;
            target=side_command;
        } else if(mode==10) {
            jet_charge=0;
            local[1]=local[1]>3000?3000:local[1]-256;
            target=side_command;
        }
        if(mode==2) {
            local[2]+=std::min(std::abs(5000-local[2]),forward_command);
            local[2]=std::clamp(local[2],-2000,5000+hover_pitch*5000/8192);
        }
        const int slide=std::abs(side_command);
        local[0]+=std::clamp(target-local[0],-slide,slide);
        velocity=local_vector(previous,local,true);
        velocity[1]=mode==2?std::max(-2048,velocity[1]-1024):std::max(-20480,velocity[1]-256);
    }
    for(int i:{0,2})velocity[i]=std::clamp(velocity[i],-8000,8000);
    forward=local[2];side=local[0];
    speed=t.root(squares32(forward,side));
}

void RaptorMotion::pose_legs() {
    if(jet_state&1) {
        if(leg_height>=500) {leg_height=500;previous_speed=0;jet_state=0;}
        else if(jet_state&32)leg_height=std::min(500,leg_height+20);
        else {
            if(!previous_speed)previous_speed=std::max(1,speed);
            leg_height=leg_height?leg_height+10:500-speed*500/previous_speed;
        }
        if(leg_height>500){leg_height=500;jet_state=0;}
    }
    if(jet_state&2)leg_height=std::max(0,leg_height-20);
    if(jet_state&16) {if(jet_frames<10)++jet_frames;else {jet_state=128;jet_frames=0;}}
    if(jet_state&64) {
        if(jet_frames<20) {++jet_frames;leg_height=std::max(0,leg_height-100);}
        else {jet_state=8;jet_frames=0;}
    }
    if(jet_state&8) {if(jet_frames<35)++jet_frames;else {jet_state=128;jet_frames=0;}}
    if(jet_state&4) {
        if(!landing_recoil) {
            if(leg_height<500)leg_height+=100;else landing_recoil=true;
        } else if(leg_height<=0) {
            landing_recoil=false;
            if(std::abs(forward)<200)jet_state|=33;
            jet_state&=~4;
        } else leg_height-=50;
    }
    leg_height=std::max(leg_height,0);
}

void RaptorMotion::animate(const SteeringTables& t,unsigned pad) {
    if(!npc && (jet_state&64) && jet_frames<20) {
        cockpit_x+=(64-cockpit_x)/3;
        cockpit_height+=(-64-cockpit_height)/3;
    }
    const bool landing_pose=(jet_state&4) || (jet_state&33)==33;
    pose_legs();
    if(!npc && landing_pose && !gait_flags){cockpit_x=63;cockpit_height=-64-leg_height;}
    if(mode==10)gait_flags=0;
    if(contact && mode==4)gait_flags=12;
    if(speed>200 && mode==9 && !gait_flags)gait_flags=3;
    if(!contact && mode==1)gait_flags=0;
    if(contact && (pad&3) && std::abs(forward)<10 && std::abs(side)<10) {mode=5;turn_in_place=1;}
    if(mode==5 || mode==6) {gait_flags=(gait_flags&~12)|3;stride[2]=143;}
    if(mode==8 && forward<200)gait_flags=(gait_flags&~12)|3;
    if(side_mode!=3) {
        if(mode==4 || mode==7)gait_flags|=12;
        else if(mode==1 || mode==2 || mode==10)gait_flags=0;
        else gait_flags|=3;
    }
    if(!gait_flags) {walking=false;return;}
    const bool run=!(gait_flags&3);
    if(run && forward_command<walk_limit) {
        mode=5;gait_flags=(gait_flags&~12)|1;tracks[0]={tracks[1].frame,0};
        return;
    }
    if(!run && !walking) {root={64,3240,135};flags=0;tracks[0]={};walking=true;}
    if(!npc && !run && !turn_in_place && forward_command>=walk_limit) {
        gait_flags=(gait_flags&~3)|4;mode=mode==6?7:4;
        tracks[1]={tracks[0].frame,0};leg_height=0;flags|=2;
        return;
    }
    if(!run && std::abs(forward)<200 && (mode<3 || mode>8)) {
        jet_state|=32;
        if(leg_height==500){gait_flags=0;jet_state&=~32;}
    }
    advance_gait(t,run,forward < -200,clock);
    if(!run && speed<1000) {
        if(mode<3 || mode>8 || side_mode==3)jet_state=(jet_state&~2)|1;
        if((mode>=3 && mode<=8) || side_mode<3)jet_state=(jet_state&~1)|2;
    }
}

steering::Matrix RaptorMotion::update(const SteeringTables& t,unsigned pad,int dt,int distance,
                                               const std::function<void(RaptorMotion&)>& sample_feet,const V* lock) {
    const auto previous=body(t);
    command(pad,dt,distance);
    move(t,dt,previous);
    if(lock)follow(t,*lock);
    else steer(pad,dt,ground_clearance);
    jets(pad,lock!=nullptr);
    if(t.cosine(aim)!=16384)head_identity=false;
    const auto chassis=body(t);
    const int pose_state=jet_state,pose_phase=jet_frames;
    if(rendered_pose.positions.empty())rendered_pose={standing_positions(t),standing_rotations(t)};
    animate(t,lock?pad&~3u:pad);
    rendered_pose=jet_pose(t,pose_state,pose_phase,rendered_pose);
    if(((pose_state&4) && !gait_flags) || ((pose_state&33)==33) || (!gait_flags && !jet_state && contact))
        rendered_pose={standing_positions(t),standing_rotations(t)};
    if(sample_feet && mode!=2 && mode!=10)sample_feet(*this);
    advance_model_gait(t);
    prior_pad=pad;
    return chassis;
}

steering::Matrix RaptorMotion::head(const SteeringTables& t,const steering::Matrix& chassis) const {
    const auto local=steering::body_matrix(t,0,aim,0);
    // SLES 80020748 clears the initial identity flag permanently on the first non-unit diagonal.
    if(head_identity)return chassis;
    steering::Matrix out{};
    for(int row=0;row<3;++row) for(int col=0;col<3;++col) {
        int dot=0;
        for(int k=0;k<3;++k)dot+=local[row*3+k]*chassis[k*3+col];
        out[row*3+col]=std::int16_t(dot>>14);
    }
    return out;
}

steering::Matrix RaptorMotion::body(const SteeringTables& t) const {
    return steering::body_matrix(t,mode==1 || mode==2 || mode==10?bank:hover_roll,hover_pitch,heading);
}
}

namespace woj::mission {
std::map<std::uint32_t,steering::Matrix> RaptorMotion::local_rotations(const SteeringTables& t) const {
    // GAMERAPT 80113250: independent head/upper-body pitch and two mirrored jets.
    return {{0x100d6,steering::euler(t,0,aim,0)}, {0x100d7,steering::euler(t,0,aim,0)},
            {0x100d9,steering::euler(t,jet_angle,0,0)}, {0x100da,steering::euler(t,-jet_angle,0,0)}};
}
} // namespace woj::mission

namespace woj::mission {
steering::Matrix raptor_limb_matrix(const SteeringTables& t,int yaw,int pitch) {
    auto m=steering::heading_matrix(t,yaw);
    const int s=t.sine(pitch),c=t.cosine(pitch);
    for(int i=0;i<3;++i) {
        const int a=m[3+i],b=m[6+i];
        m[3+i]=std::int16_t((a*c+b*s)>>14);
        m[6+i]=std::int16_t((b*c-a*s)>>14);
    }
    const int ys=t.sine(-yaw),yc=t.cosine(-yaw);
    for(int i=0;i<3;++i) {
        const int a=m[i],b=m[6+i];
        m[i]=std::int16_t((a*yc-b*ys)>>14);
        m[6+i]=std::int16_t((b*yc+a*ys)>>14);
    }
    return m;
}
RaptorLegPose raptor_leg_pose(const SteeringTables& t,steering::Vector hip,steering::Vector foot,
                             int upper,int lower,unsigned side) {
    // GAMERAPT 8011a04c, two-link inverse kinematics and the original angular quadrants.
    auto angle=[&](int a,int b) {return int(std::uint16_t(t.polar(b,a).angle));};
    auto root=[&](unsigned v) {return int(t.root(v));};
    const int dx=hip[0]-foot[0],dy=hip[1]-foot[1],dz=hip[2]-foot[2];
    const int distance=root(dx*dx+dy*dy+dz*dz);
    int divisor=(-2*lower*distance)/1024;
    if(!divisor)divisor=1;
    const int ratio=(upper*upper-distance*distance-lower*lower)/divisor;
    const int along=std::abs(ratio*lower)/1024;
    const int perpendicular=root(lower*lower-along*along);
    const int spread=perpendicular*t.cosine(0xc440)/16384;
    const int depth=perpendicular*t.sine(0xc440)/16384;
    steering::Vector offset{side&0x100?spread:-spread,along,depth};
    int yaw=16384-angle(std::abs(dz),std::abs(dx));
    if(dz<0)yaw=dx<0?yaw+32768:32768-yaw;
    else if(dx<0)yaw=65535-yaw;
    const int elevation=angle(std::abs(dy),root(dx*dx+dz*dz));
    const auto basis=raptor_limb_matrix(t,yaw,16384-elevation);
    RaptorLegPose pose;
    for(int i=0;i<3;++i) {
        pose.joint[i]=foot[i];
        for(int j=0;j<3;++j)pose.joint[i]+=(offset[j]*basis[j*3+i])>>14;
    }
    const int ux=hip[0]-pose.joint[0],uy=hip[1]-pose.joint[1],uz=hip[2]-pose.joint[2];
    const int lx=pose.joint[0]-foot[0],ly=pose.joint[1]-foot[1],lz=pose.joint[2]-foot[2];
    int up_pitch=angle(root(squares32(ux,uz)),std::abs(uy));
    if(uz>=0 && uy<0)up_pitch=32768-up_pitch;
    int down_pitch=angle(root(squares32(lx,lz)),std::abs(ly));
    if(lz<0 || ly<0)down_pitch=65535-down_pitch;
    const int projected=16384-angle(std::abs(uz),std::abs(ux));
    int up_yaw=ux>0?projected:-projected;
    if(uz<0) {
        if(ux>0 && uy>0)up_yaw=32768-projected;
        if(ux<0)up_yaw=projected-32768;
    }
    int down_yaw=angle(std::abs(lx),std::abs(lz));
    if((lz<0 && lx>=0) || (lz>=0 && lx<0))down_yaw=65535-down_yaw;
    pose.angles={up_yaw,up_pitch,0,down_yaw,down_pitch,0};
    return pose;
}
} // namespace woj::mission

namespace woj::mission {
std::map<std::uint32_t,steering::Vector> RaptorMotion::standing_positions(const SteeringTables& t) const {
    const V left_hip{-932,-64-leg_height,0},right_hip{1060,-64-leg_height,0};
    const V left_foot{-856,-3240,0},right_foot{856,-3240,0};
    const auto left=raptor_leg_pose(t,left_hip,left_foot,2181,3409,0x200);
    const auto right=raptor_leg_pose(t,right_hip,right_foot,2181,3409,0x100);
    return {{0x100df,left_hip},{0x100e0,right_hip},{0x100e1,left.joint},{0x100e6,right.joint},
            {0x100e4,left_foot},{0x100e5,left_foot},{0x100e9,right_foot},{0x100ea,right_foot},
            {0x100d6,{63,-64-leg_height,0}},{0x100d7,{63,-64-leg_height,0}}};
}
std::map<std::uint32_t,steering::Matrix> RaptorMotion::standing_rotations(const SteeringTables& t) const {
    const auto left=raptor_leg_pose(t,{-932,-64-leg_height,0},{-856,-3240,0},2181,3409,0x200);
    const auto right=raptor_leg_pose(t,{1060,-64-leg_height,0},{856,-3240,0},2181,3409,0x100);
    return {{0x100df,raptor_limb_matrix(t,left.angles[0],left.angles[1])},
            {0x100e1,raptor_limb_matrix(t,left.angles[3],left.angles[4])},
            {0x100e0,raptor_limb_matrix(t,right.angles[0],right.angles[1])},
            {0x100e6,raptor_limb_matrix(t,right.angles[3],right.angles[4])}};
}
RaptorMotion::GaitPose RaptorMotion::gait_pose(const SteeringTables& t,bool run,bool reverse,int frame,int fraction) const {
    GaitPose result;
    if(!t.raptor_gait.limbs_loaded || frame<0 || frame>=30 || fraction<0 || fraction>=30)return result;
    const int next=(frame+(reverse&&!run?29:1))%30;
    auto blend=[&](V a,V b) {for(int i=0;i<3;++i)a[i]+=(b[i]-a[i])*fraction/30;return a;};
    auto foot_rotate=[&](V foot,V hip) {
        const int dx=std::int16_t(foot[0]-hip[0]),dz=std::int16_t(foot[2]-hip[2]);
        int radius=std::int16_t(t.root(squares32(dx,dz)));if(!radius)radius=1;
        int direction=movement_direction;
        if(unsigned(direction-0x4327)<0x3cd9)direction+=0x7fff;
        if(unsigned(direction-0x8000)<0x3cd4)direction-=0x8000;
        const int angle=t.polar(dz,dx).angle+direction;
        foot[0]=hip[0]+t.sine(angle)*radius/16384;
        foot[2]=hip[2]+t.cosine(angle)*radius/16384;
        return foot;
    };
    auto side_offset=[&](V foot,bool right) {
        if(side_mode==3)return foot;
        int a=movement_direction,d;
        if(a>49151)d=65536-a;
        else if(a>32767)d=a-32768;
        else if(a>=16384)d=32768-a;
        else d=std::abs(a);
        const int offset=1400*d/16384;
        foot[2]+=(right==(a>32767)?1:-1)*offset;
        return foot;
    };
    for(int side=0;side<2;++side) {
        V hips[2],feet[2];
        for(int k=0;k<2;++k) {
            const int f=k?next:frame;
            const auto& h=t.raptor_gait.limbs[run][side*2][f];
            const auto& v=t.raptor_gait.limbs[run][side*2+1][f];
            hips[k]={h[0],(h[1]+foot_raise[side]/2)*gait_scale/1024,h[2]*gait_scale/1024};
            feet[k]=foot_rotate({v[0],v[1]+foot_raise[side],v[2]*gait_scale/1024},hips[k]);
            feet[k][1]=(feet[k][1]+3240)*gait_scale/1024-3240;
            feet[k]=side_offset(feet[k],side==1);
        }
        V hip=blend(hips[0],hips[1]),foot=blend(feet[0],feet[1]);
        if(gait_scale!=1177)hip[1]=hip[1]*gait_scale/1177-64+64*gait_scale/1177;
        hip[1]-=leg_height;
        const auto leg=raptor_leg_pose(t,hip,foot,2181,3409,side?0x100:0x200);
        const unsigned hipname=side?0x100e0:0x100df,kneename=side?0x100e6:0x100e1,footname=side?0x100e9:0x100e4;
        result.positions[hipname]=hip;result.positions[kneename]=leg.joint;
        result.positions[footname]=foot;result.positions[footname+1]=foot;
        result.rotations[hipname]=raptor_limb_matrix(t,leg.angles[0],leg.angles[1]);
        result.rotations[kneename]=raptor_limb_matrix(t,leg.angles[3],leg.angles[4]);
    }
    for(int side=0;side<2;++side)if(foot_normals[side]!=V{}) {
        const auto rotation=raptor_foot_rotation(t,heading,foot_normals[side]);
        const unsigned name=side?0x100e9:0x100e4;
        result.rotations[name]=rotation;result.rotations[name+1]=rotation;
    }
    const auto& a=t.raptor_gait.roots[run][frame];const auto& b=t.raptor_gait.roots[run][next];
    V body=blend({a[0],a[1],a[2]},{b[0],b[1],b[2]});
    body[1]=(body[1]-(run?3468:3240))*gait_scale/1177-leg_height;body[2]=0;
    result.positions[0x100d6]=body;result.positions[0x100d7]=body;
    return result;
}
RaptorMotion::GaitPose RaptorMotion::jet_pose(const SteeringTables& t,int state,int phase,const GaitPose& previous) const {
    GaitPose result=previous;
    if(result.positions.empty())result={standing_positions(t),standing_rotations(t)};
    auto blend=[](V a,V b,int n,int d) {for(int i=0;i<3;++i)a[i]+=(b[i]-a[i])*n/d;return a;};
    auto legs=[&](int kind) {
        for(int side=0;side<2;++side) {
            const unsigned hipname=side?0x100e0:0x100df,kneename=side?0x100e6:0x100e1,footname=side?0x100e9:0x100e4;
            V hip=result.positions.at(hipname),foot=result.positions.at(footname);
            if(kind==64)hip=blend(hip,{side?1014:-951,-64,0},1,3);
            if(kind==8)foot=blend({side?800:-800,-4500,0},{side?600:-600,-2300,0},phase,35);
            else foot=blend(foot,{side?(kind==64?800:600):(kind==64?-800:-600),kind==64?-4500:-3000,0},1,3);
            const auto leg=raptor_leg_pose(t,hip,foot,2181,3409,side?0x100:0x200);
            result.positions[hipname]=hip;result.positions[kneename]=leg.joint;
            result.positions[footname]=foot;result.positions[footname+1]=foot;
            result.rotations[hipname]=raptor_limb_matrix(t,leg.angles[0],leg.angles[1]);
            result.rotations[kneename]=raptor_limb_matrix(t,leg.angles[3],leg.angles[4]);
        }
    };
    if((state&16) && phase<10)legs(16);
    if((state&64) && phase<20) {
        const V body=blend(result.positions.at(0x100d6),{64,-64,0},1,3);
        result.positions[0x100d6]=body;result.positions[0x100d7]=body;
        legs(64);
    }
    if((state&64) && phase>=20) {phase=0;legs(8);}
    else if((state&8) && phase<35)legs(8);
    return result;
}
RaptorMotion::GaitPose RaptorMotion::transition_pose(const SteeringTables& t,bool opening,int phase,const GaitPose& previous) const {
    GaitPose result=previous;
    if(result.positions.empty())result={standing_positions(t),standing_rotations(t)};
    auto blend=[&](V a,V b) {for(int i=0;i<3;++i)a[i]+=(b[i]-a[i])*phase/2;return a;};
    for(int side=0;side<2;++side) {
        const unsigned hipname=side?0x100e0:0x100df,kneename=side?0x100e6:0x100e1,footname=side?0x100e9:0x100e4;
        V hip=result.positions.at(hipname),foot=result.positions.at(footname);
        V target_hip=opening?(side?V{1061,173,44}:V{-933,-176,-62}):(side?V{1060,-64,0}:V{-932,-64,0});
        V target_foot=opening?(side?V{921,-3177,1}:V{-791,-1796,-469}):(side?V{856,-3240,0}:V{-856,-3240,0});
        target_hip[1]-=leg_height;
        foot[2]=foot[2]*gait_scale/1024;target_foot[2]=target_foot[2]*gait_scale/1024;
        if(opening && !side)target_foot[1]=(target_foot[1]+3240)*gait_scale/1024-3240;
        if(!opening && side)foot[1]-=leg_height;
        hip=blend(hip,target_hip);foot=blend(foot,target_foot);
        const auto leg=raptor_leg_pose(t,hip,foot,2181,3409,side?0x100:0x200);
        result.positions[hipname]=hip;result.positions[kneename]=leg.joint;
        result.positions[footname]=foot;result.positions[footname+1]=foot;
        result.rotations[hipname]=raptor_limb_matrix(t,leg.angles[0],leg.angles[1]);
        result.rotations[kneename]=raptor_limb_matrix(t,leg.angles[3],leg.angles[4]);
    }
    result.rotations[0x100e4]=steering::euler(t,0,0,0);
    result.rotations[0x100e9]=steering::euler(t,0,0,0);
    result.positions[0x100d6]={63,-64-leg_height,0};result.positions[0x100d7]=result.positions[0x100d6];
    return result;
}
void RaptorMotion::advance_model_gait(const SteeringTables& t) {
    gait_sound={};
    if(!t.raptor_gait.limbs_loaded)return;
    npc_gait_rotation=false;
    if(!gait_flags) {model_stage=npc && mode==10?5:0;model_track={};return;}
    if(npc && model_stage==5 && side_mode==3){model_stage=0;return;}
    const bool requested_run=!(gait_flags&3);
    const bool stopping=!requested_run && std::abs(forward)<200 && (mode<3 || mode>8) && side_mode==3 && std::abs(side)<=200;
    if(npc && stopping)npc_roll=0;
    const auto npc_root=[&] {
        tracks[0]={};
        if(!walking){root={64,3240,135};stride={};flags=0;walking=true;}
    };
    if(npc && side_mode!=3 && model_stage!=2) {
        model_stage=2;model_running=requested_run;model_track={};npc_root();
    }
    if(!model_stage || (model_stage==4 && !stopping)) {
        model_stage=requested_run?2:1;model_running=requested_run;model_track={};
        if(npc && !requested_run)npc_root();
    }
    if(model_stage==4)return;
    if(requested_run!=model_running) {
        if(requested_run) {
            model_running=true;model_stage=2;model_track.frame_clock=0;
            return;
        }
        if(model_track.frame==0 || model_track.frame==12) {
            model_running=false;model_stage=2;model_track.frame_clock=0;
            return;
        }
    }
    const bool run=model_running,reverse=forward < -200 && !run;
    if(model_stage==1 || model_stage==3) {
        const bool opening=model_stage==1;
        rendered_pose=transition_pose(t,opening,model_phase,rendered_pose);
        if(++model_phase>2) {model_phase=1;model_stage=opening?2:4;model_track={};}
        return;
    }
    if(!model_track.frame_clock)model_track.frame_clock=clock;
    const int elapsed=clock-model_track.frame_clock,steps=elapsed/30,fraction=elapsed%30;
    model_track.frame_clock=clock-fraction;
    model_track.frame+=reverse?-steps:steps;
    const bool wrapped=model_track.frame<0 || model_track.frame>29;
    if(model_track.frame<0)model_track.frame=29;
    if(model_track.frame>29)model_track.frame=0;
    // GAMERAPT plays the two foot contacts and two leg movements at their model keys.
    // Running latches the previous sample, while walking can sound on consecutive updates.
    const int key=model_track.frame;
    if(!npc && (key==0 || key==8 || key==16 || key==24)) {
        const bool foot=key==8 || key==24;
        const int sample=foot ? 1243 : 1247;
        if(!run || sample!=last_gait_sample) {
            const int pan=run && !foot ? 15 : (key==8 || key==16) ? 8 : 24;
            gait_sound={sample,20+gait_scale*(foot?32:23)/1177,pan,run?276:256};
            last_gait_sample=sample;
        }
    }
    if(stopping && !run && (wrapped || (!reverse && model_track.frame==12))) {model_stage=3;return;}
    if(npc) {
        advance_gait(t,run,reverse,clock);
        if(stopping)npc_roll=0;
        auto matrix=steering::euler(t,0,aim,0);
        const auto rotate=[&](int first,int second,int angle,bool negate) {
            const int c=t.cosine(angle),s=t.sine(angle)*(negate?-1:1);
            for(int k=0;k<3;++k){const int a=matrix[first*3+k],b=matrix[second*3+k];
                matrix[first*3+k]=std::int16_t((a*c-b*s)>>14);
                matrix[second*3+k]=std::int16_t((a*s+b*c)>>14);}
        };
        rotate(0,1,npc_roll,true);rotate(0,2,npc_yaw,false);
        npc_upper=matrix;npc_gait_rotation=true;
    }
    auto pose=gait_pose(t,run,reverse,model_track.frame,fraction);
    if(!pose.positions.empty()) {
        if(npc) {
            const auto& left=pose.positions.at(0x100df);const auto& right=pose.positions.at(0x100e0);
            const int dx=std::abs(std::int16_t(right[0]-left[0]));
            const int dy=std::int16_t(right[1]-left[1]),dz=std::int16_t(right[2]-left[2]);
            npc_roll=t.polar(dx,std::abs(dy)).angle*(dy<0?-1:1);
            npc_yaw=t.polar(dx,std::abs(dz)).angle*(dz<0?1:-1);
        }
        rendered_pose=std::move(pose);
    }
}
steering::Matrix raptor_foot_rotation(const SteeringTables& t,int heading,steering::Vector normal) {
    const auto basis=steering::heading_matrix(t,std::int16_t(-heading));
    steering::Vector local{};
    for(int c=0;c<3;++c) {
        int sum=0;for(int r=0;r<3;++r)sum+=normal[r]*basis[r*3+c];
        local[c]=std::int16_t(sum>>14);
    }
    int pitch=0;
    if(local[2]) {
        const int a=t.polar(std::abs(local[2]),std::abs(local[1])).angle;
        pitch=local[2]<0?a-16384:16384-a;
    }
    return steering::euler(t,0,pitch,0);
}
RaptorMotion::GaitPose RaptorMotion::npc_pose(const SteeringTables& t) const {
    GaitPose original=rendered_pose;
    if(original.positions.empty())original={standing_positions(t),standing_rotations(t)};
    original.rotations[0x100d6]=npc_gait_rotation?npc_upper:steering::euler(t,0,aim,0);
    original.rotations[0x100d7]=steering::euler(t,0,aim,0);
    for(unsigned name:{0x100e4,0x100e5,0x100e9,0x100ea})
        if(!original.rotations.count(name))original.rotations[name]=steering::euler(t,0,0,0);
    GaitPose result;
    for(const auto& pair:std::array<std::pair<unsigned,unsigned>,10>{{
        {0x100d6,0x10063},{0x100d7,0x10064},{0x100df,0x10068},{0x100e0,0x10069},
        {0x100e1,0x1006a},{0x100e6,0x1006d},{0x100e4,0x1006b},{0x100e5,0x1006c},
        {0x100e9,0x1006e},{0x100ea,0x1006f}}}) {
        const auto p=original.positions.find(pair.first),end=original.positions.end();
        if(p!=end)result.positions[pair.second]=p->second;
        const auto m=original.rotations.find(pair.first);
        if(m!=original.rotations.end())result.rotations[pair.second]=m->second;
    }
    return result;
}
} // namespace woj::mission
