// Replay the supplied contacts and each of the two subsequent pilot turns.
// Compare PAL pilot state while it remains live. State 21 at the due turn
// causes outer-controller removal, tested separately from the inner call.
#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
namespace woj::mission {
struct ScenarioProbe {
    int cases=0,steps=0,cmd=0,flags=0,locks=0,hull=0,motion=0,mask=0,loss=0,registered=0;
    int ended=0,omitted=0;
    int fresh=0,eligible=0,seed=0;
    void select(Scenario s) {
        std::string name;
        int id,kind,phase,clock,bits,delivered,ack,health,replaced,expected;
        unsigned before,draw;
        std::cin>>name>>id>>kind>>phase>>clock>>bits>>delivered>>ack>>health>>replaced>>before>>draw>>expected;
        if(!std::cin)throw std::runtime_error("Missing selection");
        for(auto& event:s.triggers)event.armed=false;
        auto& a=s.actors.at(5);
        auto& b=s.actors.at(6);
        if(!s.pilot_orders(a) || !a.active || a.steering.initial.family!=1)throw std::runtime_error("Expected S01");
        s.prepare_aircraft(a,*s.world_);
        a.arn_collision=false;a.evasion.mode=0;
        b.active=bits&2;b.disabled=bits&16;b.destroyed=false;b.actor_class=kind;
        b.orders={delivered,ack,false};
        b.target=-1;b.steering.chosen=-1;b.steering.active=false;
        s.objects[6].flags=bits;
        const int group=int(s.objects.size());
        s.objects.push_back({-1,0,-1,-1,false,{6}});
        s.objects.push_back({-5,0,-1,6,false,{6}});
        // A singleton group or team gives the same six direct, random
        // group and first-eligible team queries as the PAL selection probe.
        int answer=0;
        for(int i=0;i<6;++i) {
            const int target=i%3==0?6:i%3==1?group:group+1;
            s.action({i<3?2u:51u,{5,target}});
            s.steering_random_=before;
            auto& c=a.steering;
            c.last_clock=c.next_callback=clock;
            s.steer_aircraft(a,*s.world_,clock,true);
            if(c.chosen==6)answer|=1<<i;
            seed+=s.steering_random_!=(i%3==1?draw:before);
        }
        ++fresh;
        eligible+=answer!=expected;
    }
    void life(Scenario s) {
        unsigned seeds[3];
        int right,due,mission,pilot,role,profile,order,group,extra;
        std::string phase;
        std::cin>>right>>due>>seeds[0]>>seeds[1]>>seeds[2]>>mission>>pilot>>role>>profile>>order>>group>>phase>>extra;
        for(auto& e:s.triggers)e.armed=false;
        s.fired.clear();
        auto& a=s.actors.at(pilot);
        auto& c=a.steering;
        if(!a.active)s.action({5,{pilot}});
        if(!s.pilot_orders(a) || role!=aircraft_role(a,s.player_id) || int(c.profile_flags&3)!=profile)
            throw std::runtime_error("Unexpected pilot or profile");
        s.prepare_aircraft(a,*s.world_);
        a.arn_collision=false;a.evasion.mode=0;c.visible=false;
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{1000},{}});
        s.triggers.push_back({10,{pilot,0},{{0,{timer}}}});
        s.triggers.back().armed=true;
        const int owner=group?int(s.objects.size()):pilot;
        if(group)s.objects.push_back({-1,0,-1,-1,false,{pilot}});
        auto post=[&](int clock) {
            s.action_clock_=clock;
            s.action({order==6?3u:2u,{owner,right}});
        };
        ++cases;
        const bool breakup=extra>400 && role==15;
        for(int i=0;i<7;++i) {
            int delivered,ack,bits,target,hp,state,choice;
            std::string accepted;
            std::cin>>delivered>>ack>>bits>>target>>hp>>state>>choice>>accepted;
            if(!std::cin)throw std::runtime_error("Bad input");
            if(i==0) {
                a.order=order==6?2:3;a.target=target;a.epp_attack=false;
                a.orders={order,order,false};
                a.hull=hp;
                c.chosen=c.reference=target;c.state=state;c.command=a.order;
                c.last_clock=due-450;c.next_callback=due;
                c.generation=a.order_generation;
                s.objects.at(pilot).flags&=~16;
                continue;
            }
            if(i==1) {
                if(phase=="before")post(due-425);
                s.action_clock_=due-400;
                s.damage(pilot,a.hull,s.player_id,false);
            }
            if(i==2 && phase=="between")post(due-300);
            if(i==3 && extra) {
                s.action_clock_=due-100;
                s.damage(pilot,extra,s.player_id,extra==1);
            }
            if(i==4 && phase=="after")post(due-50);
            if(i>=5) {
                if(i==6 && breakup) {++omitted;continue;}
                if(i==6 && phase=="crash")post(due+25);
                const int when=i==5?due:due+50;
                c.last_clock=c.next_callback=when;
                s.steering_random_=seeds[i-4];
                if(a.active)s.steer_aircraft(a,*s.world_,when,true);
            }
            const bool removed=breakup && i==5;
            ++steps;
            cmd+=a.orders.delivered!=delivered || a.orders.acknowledged!=ack;
            hull+=a.hull!=hp;
            motion+=c.state!=state;
            registered+=std::count(s.targetRegistry().begin(),s.targetRegistry().end(),pilot)!=int(!removed);
            if(removed) {
                ++ended;
                loss+=a.active || s.fired.size()!=1 || s.fired[0]!=timer+1 || !s.triggers[timer].armed ||
                      s.triggers[timer].due!=unsigned(due+1000);
                continue;
            }
            flags+=(a.active*2+a.orders.pending*4+(s.objects[pilot].flags&16))!=bits;
            locks+=c.chosen!=target;
            loss+=!s.fired.empty();
            int observed=0;
            for(int k=0;k<6;++k)if(a.orders.selectable(a.active,s.objects[pilot].flags&16,k>=3,k%3==0))
                observed|=1<<k;
            mask+=choice!=observed;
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
        if(kind=="life")q.life(session.scenario);
        else if(kind=="fresh")q.select(session.scenario);
        else throw std::runtime_error("Bad case");
    }
    std::cout<<q.cases<<" cases "<<q.steps<<" samples "<<q.ended<<" terminal "<<q.omitted<<" omitted "
             <<q.cmd<<" command "<<q.flags<<" flags "<<q.hull<<" hull "<<q.motion<<" motion "<<q.locks<<" locks "
             <<q.mask<<" mask "<<q.registered<<" registry "<<q.loss<<" loss "<<q.fresh<<" fresh "<<q.eligible<<" eligible "<<q.seed<<" seeds\n";
    return !q.cases || q.seed || q.eligible || q.cmd || q.flags || q.hull || q.motion || q.locks || q.mask || q.registered || q.loss;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 2;
}
