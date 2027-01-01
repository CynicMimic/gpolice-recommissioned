// Compare continuous city pilot callbacks, starting from the first supplied
// PAL transform. Only visibility and target position are external per turn.
#include "session.hpp"
#include "dome_route.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace woj::mission {
struct ScenarioProbe {
    int flights=0,turns=0,excluded=0,boundaries=0;
    int replies=0,notices=0,shots=0,to_player=0,gun=0,cooldown=0,roster=0;
    int timing=0,state=0,lock=0,position=0,velocity=0,angles=0,obstacles=0,random=0,edges=0;

    template<class T> static void read(T& values) {
        for(auto& v:values)std::cin>>v;
        if(!std::cin)throw std::runtime_error("Incomplete pilot vector");
    }
    static Vec3 vec(steering::Vector p) {
        return {double(p[0]),double(p[1]),double(p[2])};
    }
    static void setup(Scenario& s,int pilot,int target) {
        for(auto& e:s.triggers)e.armed=false;
        s.action_clock_=93000;
        auto& a=s.actors.at(pilot);
        auto& b=s.actors.at(target);
        if(!a.active)s.action({5,{pilot}});
        if(!s.pilot_orders(a) || !a.active || !b.active || s.world_->space)
            throw std::runtime_error("Expected an original city pilot and a live target");
        s.prepare_aircraft(a,*s.world_);
        // The PAL trial only dispatches the pilot callback. Exclude the
        // separate body contact queue and hold the supplied target steady.
        a.arn_collision=false;
        a.evasion.mode=0;
        b.steering.active=false;
        b.velocity={};
        b.target=b.steering.chosen=-1;
    }

    void flight(Scenario s,bool reply=false) {
        std::string mode;
        if(reply) {
            std::cin>>mode;
            ++replies;
        }
        int pilot,target,visible,start;
        unsigned action,seed;
        std::string path;
        std::cin>>pilot>>target>>action>>visible>>path>>start>>seed;
        if(!std::cin || (action!=2 && action!=3 && action!=51))
            throw std::runtime_error("Bad pursuit order");
        setup(s,pilot,target);
        auto& a=s.actors[pilot];
        auto& c=a.steering;
        auto& m=c.motion;
        read(c.position);read(c.fraction);read(m.velocity);
        std::cin>>c.last_clock;
        read(c.orientation);
        std::cin>>m.pitch>>m.bank>>m.yaw>>m.requested;
        steering::Vector player;
        read(player);
        s.actors[s.player_id].position=vec(player);
        std::cin>>s.formation_slot_>>m.top_speed>>m.obstacles>>m.probe_countdown;
        read(m.acceleration);
        int limit,count;
        std::cin>>m.turn_ticks>>m.turn_limit>>limit>>count;
        if(!std::cin || count<1 || count>limit)throw std::runtime_error("Bad turn count");
        ++flights;
        excluded+=limit-count;
        a.position=vec(c.position);
        c.next_callback=start;
        c.visible=visible;
        s.action_clock_=start-1;
        s.action({action,{pilot,target}});
        s.steering_random_=seed;
        bool reported=false;
        for(int j=0;j<count;++j) {
            int when,motion,saved,next,pitch,bank,yaw,blocked,probes,flags;
            unsigned after,requested;
            steering::Vector dest,pos,frac,v;
            std::cin>>when;
            read(dest);
            std::cin>>motion>>saved>>next>>after;
            read(pos);read(frac);read(v);
            std::cin>>pitch>>bank>>yaw>>requested>>blocked>>probes>>flags;
            int sent=0,rounds=0,player_count=0,deadline=0,first=-1,second=-1;
            unsigned refresh=0;
            if(reply) {
                read(player);
                std::cin>>sent>>rounds>>player_count>>deadline>>refresh>>first>>second;
                s.actors[s.player_id].position=vec(player);
                if(sent) {
                    s.action_clock_=when-1;
                    s.attacked(s.player_id,pilot);
                    ++notices;
                }
                shots+=rounds;
                to_player+=player_count;
            }
            const auto old=s.rounds().size();
            if(!std::cin)throw std::runtime_error("Incomplete pilot turn");
            s.actors[target].position=vec(dest);
            if(c.next_callback!=when)throw std::runtime_error("Wrong callback clock");
            s.clock=double(when)/1040;
            s.action_clock_=when;
            s.steer_aircraft(a,*s.world_,when,true);
            ++turns;
            const int prior=failures();
            int aimed=0;
            if(reply) {
                for(auto k=old;k<s.rounds().size();++k)
                    aimed+=s.rounds()[k].paired_target==s.player_id;
                gun+=int(s.rounds().size()-old)!=rounds || aimed!=player_count;
                cooldown+=a.guns.ready_at!=deadline || unsigned(a.guns.target_refresh)!=refresh;
                const auto& list=s.aggressors[pilot];
                roster+=list.size()>2 || (list.empty()?-1:list[0].actor)!=first ||
                        (list.size()<2?-1:list[1].actor)!=second;
            }
            timing+=c.next_callback!=next;
            state+=c.state!=motion || c.gate_return_state!=saved || unsigned(m.requested)!=requested;
            lock+=a.orders.acknowledged!=(action==3?7:6) || a.orders.pending || c.chosen!=target ||
                  (s.objects[pilot].flags&8)!=flags;
            position+=c.position!=pos || c.fraction!=frac;
            velocity+=m.velocity!=v;
            angles+=m.pitch!=pitch || m.bank!=bank || m.yaw!=yaw;
            obstacles+=m.obstacles!=blocked || m.probe_countdown!=probes;
            random+=s.steering_random_!=after;
            if(!reported && prior!=failures()) {
                std::cerr<<"pilot "<<pilot<<" order "<<action<<" visibility "<<visible<<" "<<path
                         <<" turn "<<j<<" clock "<<when<<" state "<<motion<<"/"<<c.state
                         <<" prior "<<saved<<"/"<<c.gate_return_state<<" velocity "<<v[0]<<"/"<<m.velocity[0]
                         <<" seed "<<after<<"/"<<s.steering_random_<<" probes "<<probes<<"/"<<m.probe_countdown
                         <<" blocked "<<blocked<<"/"<<m.obstacles;
                if(reply)std::cerr<<" "<<mode<<" player "<<player_count<<"/"<<aimed
                         <<" ready "<<deadline<<"/"<<a.guns.ready_at
                         <<" refresh "<<refresh<<"/"<<unsigned(a.guns.target_refresh)
                         <<" roster "<<first<<"/"<<(s.aggressors[pilot].empty()?-1:s.aggressors[pilot][0].actor);
                std::cerr<<"\n";
                reported=true;
            }
        }
    }

    void boundary(Scenario s) {
        int pilot,when,motion,pitch,bank,yaw;
        unsigned seed;
        steering::Vector pos,dest,goal,v;
        std::cin>>pilot>>when>>seed;
        read(pos);read(dest);
        std::cin>>motion;
        read(goal);read(v);
        std::cin>>pitch>>bank>>yaw;
        if(!std::cin)throw std::runtime_error("Incomplete boundary");
        setup(s,pilot,9);
        auto& a=s.actors[pilot];
        auto& c=a.steering;
        auto& m=c.motion;
        c.position=pos;c.fraction={};m.velocity={};
        a.position=vec(pos);
        s.actors[9].position=vec(dest);
        c.last_clock=c.next_callback=when;
        c.visible=false;
        s.action_clock_=when-1;
        s.action({2,{pilot,9}});
        s.steering_random_=seed;
        s.steer_aircraft(a,*s.world_,when,true);
        ++boundaries;
        const bool bad=c.chosen!=9 || c.state!=motion || c.gate_course!=(goal!=steering::Vector{}) ||
                       m.velocity!=v || m.pitch!=pitch || m.bank!=bank || m.yaw!=yaw;
        if(bad && !edges)std::cerr<<"boundary "<<pilot<<" z "<<pos[2]<<" to "<<dest[2]<<"\n";
        edges+=bad;
    }
    int failures() const {
        return gun+cooldown+roster+timing+state+lock+position+velocity+angles+obstacles+random+edges;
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
        if(kind=="flight")q.flight(session.scenario);
        else if(kind=="reply")q.flight(session.scenario,true);
        else if(kind=="boundary")q.boundary(session.scenario);
        else throw std::runtime_error("Bad input row");
    }
    if(q.replies)std::cout<<q.replies<<" replies "<<q.notices<<" notices "<<q.shots<<" shots "
                            <<q.to_player<<" aimed "<<q.gun<<" differing "<<q.cooldown<<" cooldown "
                            <<q.roster<<" roster ";
    std::cout<<q.flights<<" flights "<<q.turns<<" turns "<<q.excluded<<" excluded "<<q.boundaries
             <<" boundaries "<<q.timing<<" timing "<<q.state<<" state "<<q.lock<<" lock "<<q.position
             <<" position "<<q.velocity<<" velocity "<<q.angles<<" angles "<<q.obstacles
             <<" obstacles "<<q.random<<" random "<<q.edges<<" edges\n";
    return !q.flights || q.failures();
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 2;
}
