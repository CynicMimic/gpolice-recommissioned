// Check the team selected at each live pilot turn and the order of its
// aggressors. PAL supplies the initial transform, target and player poses.
#include "session.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace woj::mission {
struct ScenarioProbe {
    int cases=0,turns=0,rounds=0,to_player_total=0,pulses=0;
    int join=0,leave=0,personal=0,shared=0,shot=0,pose=0,cooldown=0,random=0,motion=0;
    using Lists=std::array<int,8>;
    template<class T> static void read(T& values) {
        for(auto& v:values)std::cin>>v;
        if(!std::cin)throw std::runtime_error("Incomplete team vector");
    }
    static Vec3 vec(steering::Vector p) {
        return {double(p[0]),double(p[1]),double(p[2])};
    }
    int failures() const {return join+leave+personal+shared+shot+pose+cooldown+random+motion;}

    void flight(Scenario s) {
        int pilot,peer,target,near,visible,mode,start;
        unsigned action,seed;
        std::cin>>pilot>>peer>>target>>action>>near>>visible>>mode>>start>>seed;
        if(!std::cin || (action!=2 && action!=51) || s.player_id!=4)
            throw std::runtime_error("Unexpected team case");
        for(auto& e:s.triggers)e.armed=false;
        s.action_clock_=93000;
        for(int id:{pilot,peer})s.action({5,{id}});
        auto& a=s.actors.at(pilot);
        auto& b=s.actors.at(target);
        auto& player=s.actors.at(4);
        if(!a.active || !s.actors.at(peer).active || !b.active || !s.pilot_orders(a) || s.world_->space)
            throw std::runtime_error("Expected a pair of city pilots");
        s.prepare_aircraft(a,*s.world_);
        a.arn_collision=false;
        a.evasion.mode=0;
        b.steering.active=false;
        b.velocity={};
        b.target=b.steering.chosen=-1;
        auto& c=a.steering;
        auto& m=c.motion;
        read(c.position);read(c.fraction);read(m.velocity);
        std::cin>>c.last_clock;
        read(c.orientation);
        std::cin>>m.pitch>>m.bank>>m.yaw>>m.requested>>s.formation_slot_>>m.top_speed
                >>m.obstacles>>m.probe_countdown;
        read(m.acceleration);
        std::cin>>m.turn_ticks>>m.turn_limit;
        steering::Vector dest,cargo;
        read(dest);read(cargo);
        if(target!=9) {
            s.actors[9].position=vec(cargo);
            s.actors[9].velocity={};
            s.actors[9].steering.active=false;
        }
        a.position=vec(c.position);
        c.visible=visible;
        c.next_callback=start;
        Lists expected;
        read(expected);
        int items,count;
        std::cin>>items>>count;
        if(!std::cin || items<1 || items>8 || count!=24)throw std::runtime_error("Invalid team script");
        const int team=int(s.objects.size());
        s.objects.push_back({-5,0,-1,-1,false,{}});
        auto lists=[&] {
            Lists result{-1,0,-1,0,-1,0,-1,0};
            for(int id:{pilot,team}) {
                int index=id==pilot?0:4;
                const auto& values=s.aggressors[id];
                // The PAL pair has at most two nodes. Mark a larger list
                // as mismatched while keeping the rest of the comparison.
                if(values.size()>2) {result[index]=-2;continue;}
                for(const auto& value:values) {
                    result[index++]=value.actor;
                    result[index++]=int(value.clock);
                }
            }
            return result;
        };
        for(int j=0;j<items;++j) {
            unsigned code;
            int first,second;
            std::cin>>code>>first>>second;
            if(!std::cin || (code!=39 && code!=41))throw std::runtime_error("Invalid team action");
            s.action_clock_=start-10+j;
            s.action({code,{first?first:team,second}});
        }
        ++cases;
        s.action_clock_=start-1;
        s.action({action,{pilot,target}});
        join+=lists()!=expected || s.objects[pilot].team!=(mode?team:-1);
        s.steering_random_=seed;
        bool reported=false;
        int when=0;
        for(int j=0;j<count;++j) {
            int state,next,ready,secondary,guns,aimed,epp;
            unsigned after,refresh;
            steering::Vector point;
            steering::Matrix basis;
            std::cin>>when;
            read(point);
            std::cin>>state>>next>>after;
            read(expected);
            std::cin>>ready>>secondary>>refresh>>guns>>aimed>>epp;
            read(basis);
            b.position=vec(dest);
            player.position=vec(point);
            if(j==4) {
                s.action_clock_=when-1;
                s.attacked(s.player_id,pilot);
            }
            const auto old=s.rounds().size();
            const auto prior=failures();
            s.clock=double(when)/1040;
            s.action_clock_=when;
            s.steer_aircraft(a,*s.world_,when,true);
            ++turns;
            int secondary_shots=0,to_player=0;
            for(auto k=old;k<s.rounds().size();++k) {
                const auto& round=s.rounds()[k];
                if(round.weapon==FlightWeapon::epp) {
                    ++secondary_shots;
                    pose+=round.launch_pose!=basis;
                } else {
                    ++rounds;
                    to_player+=round.paired_target==s.player_id;
                }
            }
            to_player_total+=to_player;
            pulses+=secondary_shots;
            shot+=int(s.rounds().size()-old)!=guns+epp || secondary_shots!=epp || to_player!=aimed;
            cooldown+=a.guns.ready_at!=ready || a.guns.secondary_ready_at!=secondary ||
                      unsigned(a.guns.target_refresh)!=refresh;
            random+=s.steering_random_!=after;
            motion+=c.next_callback!=next || c.state!=state || c.chosen!=target;
            const auto actual=lists();
            personal+=!std::equal(expected.begin(),expected.begin()+4,actual.begin());
            shared+=!std::equal(expected.begin()+4,expected.end(),actual.begin()+4);
            if(prior!=failures() && !reported) {
                std::cerr<<"pilot "<<pilot<<" target "<<target<<" order "<<action<<" near "<<near<<" visible "<<visible
                         <<" mode "<<mode<<" turn "<<j<<" expected/actual";
                for(int i=0;i<8;++i)std::cerr<<" "<<expected[i]<<"/"<<actual[i];
                std::cerr<<" ready "<<ready<<"/"<<a.guns.ready_at<<" EPP "<<secondary
                         <<"/"<<a.guns.secondary_ready_at<<" seed "<<after<<"/"<<s.steering_random_<<"\n";
                reported=true;
            }
        }
        for(int member:{pilot,peer}) {
            s.action_clock_=++when;
            s.action({42,{team,member}});
            read(expected);
            leave+=s.objects[member].team!=-1 || lists()!=expected;
        }
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO))return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    session.field(1);
    ScenarioProbe q;
    std::string kind;
    while(std::cin>>kind) {
        if(kind!="team")throw std::runtime_error("Unknown team case");
        q.flight(session.scenario);
    }
    std::cout<<q.cases<<" cases, "<<q.turns<<" turns, "<<q.rounds<<" rounds, "<<q.to_player_total
             <<" to player, "<<q.pulses<<" EPPs. Mismatches on join "<<q.join<<", leave "<<q.leave
             <<", personal "<<q.personal<<", team "<<q.shared<<", shots "<<q.shot<<", aim "<<q.pose
             <<", cooldown "<<q.cooldown<<", seed "<<q.random<<", motion "<<q.motion<<"\n";
    return q.cases && !q.failures()?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
