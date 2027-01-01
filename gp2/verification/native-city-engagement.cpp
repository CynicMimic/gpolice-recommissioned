// Compare isolated S12 escort interception and S23 TeamDefend release.
#include "session.hpp"
#include "city_course.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace woj::mission {
struct ScenarioProbe {
    int flights=0,turns=0,shots=0,to_player=0,tracking=0;
    int timing=0,state=0,orders=0,pose=0,motion=0,random=0,aim=0;
    int failures() const {return timing+state+orders+pose+motion+random+aim;}

    template<class T> static void read(T& values) {
        for(auto& v:values)std::cin>>v;
        if(!std::cin)throw std::runtime_error("Incomplete pilot vector");
    }
    static Vec3 vec(steering::Vector p) {
        return {double(p[0]),double(p[1]),double(p[2])};
    }
    void flight(Scenario s,bool relock) {
        int mission,pilot,mode,visible,start;
        unsigned seed;
        std::cin>>mission>>pilot>>mode>>visible>>start>>seed;
        if(!std::cin || (mission!=12 && mission!=23) || s.player_id!=4)
            throw std::runtime_error("Unexpected mission");
        for(auto& e:s.triggers)e.armed=false;
        const bool escort=mission==12 && pilot==24;
        const int target=mission==23?5:escort?29:4;
        if(mission==12) {
            s.action_clock_=90000;
            s.action({6,{104}});
            s.action_clock_=93000;
            s.action({5,{pilot}});
            s.action({escort?3u:2u,{pilot,4}});
            if(escort)s.action({5,{29}});
            if(relock)s.action({5,{28}});
        } else {
            s.action_clock_=24540;
            s.action({6,{34}});
            for(int i=21;i<=24;++i)s.action({42,{131,i}});
            s.action({2,{113,109}});
        }
        auto& a=s.actors.at(pilot);
        auto& b=s.actors.at(target);
        auto& player=s.actors.at(4);
        if(!s.pilot_orders(a) || !a.active || !b.active || s.world_->space)
            throw std::runtime_error("Expected an urban pilot");
        s.prepare_aircraft(a,*s.world_);
        a.arn_collision=false;
        a.evasion.mode=0;
        for(auto* actor:{&b,&player}) {
            actor->steering.active=false;
            actor->velocity={};
            actor->target=actor->steering.chosen=-1;
        }
        auto& c=a.steering;
        auto& m=c.motion;
        read(c.position);read(c.fraction);read(m.velocity);
        std::cin>>c.last_clock;
        read(c.orientation);
        std::cin>>m.pitch>>m.bank>>m.yaw>>m.requested>>s.formation_slot_>>m.top_speed
                >>m.obstacles>>m.probe_countdown;
        read(m.acceleration);
        std::cin>>m.turn_ticks>>m.turn_limit;
        read(player.steering.orientation);read(b.steering.orientation);
        int count;
        std::cin>>count;
        if(!std::cin || count<1 || count>500)throw std::runtime_error("Unexpected turn count");
        ++flights;
        a.position=vec(c.position);
        c.next_callback=start;
        c.visible=visible;
        s.steering_random_=seed;
        bool reported=false;
        for(int j=0;j<count;++j) {
            int when,current,saved,next,pitch,bank,yaw,blocked,probes,flags;
            unsigned after,requested;
            steering::Vector here,there,pos,frac,v;
            std::cin>>when;
            read(here);read(there);
            std::cin>>current>>saved>>next>>after;
            read(pos);read(frac);read(v);
            std::cin>>pitch>>bank>>yaw>>requested>>blocked>>probes>>flags;
            int sent,ack,chosen,guns,aimed,ready,slots;
            std::cin>>sent>>ack>>chosen>>guns>>aimed>>ready>>slots;
            if(!std::cin)throw std::runtime_error("Incomplete pilot turn");
            if(target!=4)b.position=vec(there);
            player.position=vec(here);
            if(relock && j==mode) {
                s.action_clock_=when-1;
                if(escort) {
                    auto& peer=s.actors[28];
                    auto ahead=c.position;
                    for(int k=0;k<3;++k)ahead[k]+=2*c.orientation[6+k];
                    peer.steering.active=false;
                    peer.position=vec(ahead);peer.velocity={};
                    s.action({39,{28,pilot}});
                } else s.action({6,{5}});
            }
            if(escort) {
                s.action_clock_=when-1;
                if(j==2)s.addAggressor(4,29);
                if(j==48)s.action({6,{29}});
            }
            const auto old=s.rounds().size();
            if(c.next_callback!=when)throw std::runtime_error("Wrong callback clock");
            s.clock=double(when)/1040;
            s.action_clock_=when;
            s.steer_aircraft(a,*s.world_,when,true);
            ++turns;
            int to4=0;
            for(auto k=old;k<s.rounds().size();++k)
                to4+=s.rounds()[k].paired_target==4;
            const int prior=failures();
            shots+=guns;to_player+=aimed;
            tracking+=chosen==29 && ack==6 && sent==7;
            timing+=c.next_callback!=next;
            state+=c.state!=current || c.gate_return_state!=saved || unsigned(m.requested)!=requested ||
                   s.formation_slot_!=slots;
            orders+=a.orders.delivered!=sent || a.orders.acknowledged!=ack || c.chosen!=chosen ||
                    (s.objects[pilot].flags&8)!=(flags&8) || a.orders.pending!=bool(flags&4);
            pose+=c.position!=pos || c.fraction!=frac || m.pitch!=pitch || m.bank!=bank || m.yaw!=yaw;
            motion+=m.velocity!=v || m.obstacles!=blocked || m.probe_countdown!=probes;
            random+=s.steering_random_!=after;
            aim+=int(s.rounds().size()-old)!=guns || aimed!=to4 || a.guns.ready_at!=ready;
            if(!reported && prior!=failures()) {
                std::cerr<<pilot<<" "<<mode<<" "<<visible<<" turn "<<j<<" state "<<current<<"/"<<c.state
                         <<" vx "<<v[0]<<"/"<<m.velocity[0]<<" seed "<<after<<"/"<<s.steering_random_
                         <<" flags "<<flags<<"/"<<((s.objects[pilot].flags&8)|int(a.orders.pending)*4)
                         <<" cmd "<<sent<<":"<<ack<<"/"<<a.orders.delivered<<":"<<a.orders.acknowledged
                         <<" target "<<chosen<<"/"<<c.chosen<<" slots "<<slots<<"/"<<s.formation_slot_
                         <<" ready "<<ready<<"/"<<a.guns.ready_at<<" speed "<<requested<<"/"<<m.requested
                         <<" pos "<<pos[0]<<"/"<<c.position[0]<<" yaw "<<yaw<<"/"<<m.yaw
                         <<" blocked "<<blocked<<"/"<<m.obstacles<<" probes "<<probes<<"/"<<m.probe_countdown<<"\n";
                reported=true;
            }
        }
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)return 2;
    if(std::string(argv[1])=="--goals") {
        int total=0,failures=0;
        std::string kind;
        while(std::cin>>kind) {
            Aabb domain{};
            steering::Vector goal{};
            int x,z;
            std::cin>>domain.min.x>>domain.min.z>>domain.max.x>>domain.max.z
                    >>goal[0]>>goal[2]>>x>>z;
            if(!std::cin || kind!="goal")throw std::runtime_error("Invalid goal");
            limit_city_goal(domain,goal);
            ++total;
            failures+=goal[0]!=x || goal[2]!=z;
        }
        std::cout<<total<<" horizontal city goals, "<<failures<<" differences"<<std::endl;
        return !total || failures;
    }
    if(SDL_Init(SDL_INIT_AUDIO))return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    session.field(1);
    ScenarioProbe q;
    std::string kind;
    while(std::cin>>kind) {
        if(kind!="engagement" && kind!="relock")throw std::runtime_error("Unexpected input");
        q.flight(session.scenario,kind=="relock");
    }
    std::cout<<q.flights<<" flights "<<q.turns<<" turns "<<q.shots<<" shots "<<q.to_player
             <<" aimed at 4 "<<q.tracking<<" intercept turns. Differences in timing "<<q.timing
             <<", state "<<q.state<<", orders "<<q.orders<<", pose "<<q.pose<<", motion "<<q.motion
             <<", seed "<<q.random<<", firing "<<q.aim<<"\n";
    return !q.flights || q.failures();
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 2;
}
