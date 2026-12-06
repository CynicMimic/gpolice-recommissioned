#pragma once
#include "vehicle_raptor.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace woj::mission {
// GAMERAPT 8011b0fc..b12c: constructor deadline before its32-clock loop.
inline int raptor_initial_delay(unsigned random) {return 32+int(random%32);}
struct RaptorNavigation {
    int bias=0,obstacles=0,previous_obstacles=0,height_delta=0;
    int jump_type=0,jump_clock=0,landing_clock=0,collision_region=0;
    int jump_strength() const {return jump_type==1?2500:jump_type==2?8000:jump_type==3?12500:20000;}
    void jump(RaptorMotion& m,int now) {
        if(now-landing_clock<=999 || m.mode==1 || m.mode==10)return;
        m.jet_charge=jump_strength();m.mode=1;jump_clock=now;
        m.forward_command=std::abs(m.forward_command)<500?13000:13500;
    }
    void animation_flags(RaptorMotion& m) const {
        if(m.mode==10)m.gait_flags=0;
        if(m.contact==1 && m.mode==4)m.gait_flags=12;
        if(m.speed>200 && m.mode==9 && !m.gait_flags)m.gait_flags=3;
        if(m.mode==1 && !m.contact)m.gait_flags=0;
        if(m.mode==5 || m.mode==6)m.gait_flags=(m.gait_flags&~12)|3;
        if(m.mode==8 && m.forward<200)m.gait_flags=(m.gait_flags&~12)|3;
        if(m.side_mode!=3) {
            if(m.mode==4 || m.mode==7)m.gait_flags|=12;
            else if(m.mode==1 || m.mode==2 || m.mode==10)m.gait_flags=0;
            else m.gait_flags|=3;
        }
        // NPC 1335c uses only the external model scheduler; it never invokes
        // player's 16954 jet/leg transition or the internal root scheduler.
    }
    void advance(RaptorMotion& m,const SteeringTables& t,int now,int clearance,int ceiling,int height,
                 const steering::Matrix& previous_body) {
        const int elapsed=std::max(1,now-m.clock);m.clock=now;m.npc_period=elapsed;
        if(clearance>=0)m.ground_clearance=clearance;
        m.contact=clearance<0 || clearance<=3740?(clearance>=0 && clearance<2500?2:1):0;
        if(m.jet_charge) {
            const int elapsed_jump=now-jump_clock;
            if(elapsed_jump<1000 && height<ceiling-8000) {
                m.jet_charge=jump_strength()-jump_strength()*elapsed_jump/1000;m.mode=1;
            } else {m.jet_charge=0;m.mode=10;jump_clock=now;}
        }
        if(m.contact==1 && m.mode==10){m.mode=9;landing_clock=now;}
        if(m.contact==2)m.velocity[1]=1000;
        const auto add=[](int a,int b){return int(std::int16_t(a+b));};
        switch(m.mode) {
        case 4:m.forward_command=std::min(6346,add(m.forward_command,64));break;
        case 5:case 6: {
            const int step=m.mode==5?128:256;
            if(m.forward_command<0)m.forward_command=add(m.forward_command,step);
            m.forward_command=std::min(3994,add(m.forward_command,step));break;
        }
        case 7:m.forward_command=std::min(6346,add(m.forward_command,128));break;
        case 8:
            if(m.forward_command>0)m.forward_command=add(m.forward_command,-128);
            m.forward_command=std::max(-3994,add(m.forward_command,-128));break;
        case 9:m.forward_command=0;break;
        }
        if(m.mode!=1) {
            if(m.side_mode==1)m.side_command=std::min(3994,add(m.previous_side_mode==2?0:m.side_command,128));
            if(m.side_mode==2)m.side_command=std::max(-3994,add(m.previous_side_mode==1?0:m.side_command,-128));
            if(m.side_mode==3)m.side_command=0;
        }
        m.contact_phase=m.mode==1?3:m.contact==1?(m.forward_command>4?1:2):(m.velocity[1]<0?4:3);
        m.move(t,elapsed,previous_body);
        if(m.mode!=2 && m.mode!=10)m.hover_pitch=0;
        if(m.mode==2) {
            if(m.side_mode==1)m.hover_roll=std::max(-4096,m.hover_roll-256);
            else if(m.side_mode==2)m.hover_roll=std::min(4096,m.hover_roll+256);
            else {m.hover_roll-=m.hover_roll/16;if(std::abs(m.hover_roll)<=16)m.hover_roll=0;}
        } else m.hover_roll=0;
    }
    void turn(RaptorMotion& m,int desired) const {
        const unsigned goal=std::uint16_t(desired+bias);
        if(m.direction_mode==1) {
            if(unsigned(m.heading+m.movement_direction)!=goal)m.movement_direction=int(goal)-m.heading;
        } else if(m.direction_mode==2) {
            if(!m.movement_direction)m.direction_mode=0;
            else m.movement_direction=0;
        } else {
            unsigned old=std::uint16_t(m.heading-(m.heading<0));
            if(std::abs(int(old)-int(goal))<392)m.heading=std::int16_t(goal);
            else {
                const bool positive=old<goal?old+32768>=goal:int(old)-32768>int(goal);
                m.heading=std::int16_t(m.heading+(positive?392:-392));
            }
        }
    }
    void order(RaptorMotion& m,const SteeringTables& t,steering::Vector delta,
               int speed_limit,int now,int peer_angle,unsigned blocked) {
        if(std::abs(delta[0])<20000 && std::abs(delta[2])<20000)m.mode=9;
        else {
            if(m.mode==9)m.mode=5;
            if(speed_limit!=-1) {
                if(speed_limit>0 && speed_limit<m.forward_command)m.mode=9;
                if(speed_limit<0) {
                    if(speed_limit<m.forward_command)m.mode=8;
                    if(m.forward_command<speed_limit)m.mode=9;
                }
                if(std::abs(speed_limit)<200)m.mode=9;
            }
            height_delta=delta[1];turn(m,t.polar(delta[2],delta[0]).angle);
            if(!peer_angle) {if(m.direction_mode!=1)m.movement_direction=0;}
            else {
                m.direction_mode=3;
                const bool close=std::abs(peer_angle-m.movement_direction)<1024;
                m.movement_direction=peer_angle;
                if(!close) {
                    if(m.movement_direction>65535)m.movement_direction-=65535;
                    if(m.movement_direction<0)m.movement_direction+=65535;
                }
            }
        }
        if(m.speed<11)return;
        previous_obstacles=obstacles;
        obstacles=m.mode==1 || m.mode==10?0:int(blocked);
        if(obstacles&1024)m.mode=9;
        if((obstacles&31) && (obstacles&1) && m.mode!=1) {
            if(obstacles&256)bias-=384;
            else if(obstacles&512)bias+=384;
            else if(obstacles&64)jump(m,now);
        } else {
            bias+=bias>0?-384:bias<0?384:0;
            if(std::abs(bias)<384)bias=0;
        }
    }
};
}
