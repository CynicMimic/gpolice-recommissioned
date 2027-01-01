// Read aircraft-scenario-rows.py for the supplied imported mission.
// Exercise the game action and pilot callbacks with controlled HUD states.
#include "session.hpp"
#include "dome_route.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>

namespace woj::mission {
struct ScenarioProbe {
    int posted=0,replaced=0,retained=0,steps=0;
    int command=0,registry=0,listener=0,motion=0,hull=0,locks=0,search=0,wakes=0;
    int other_motion=0,ordered=0,courses=0,paths=0,points=0;
    bool supplied_motion=false;
    struct Snapshot {
        int active,delivered,acknowledged,pending,state,due,registered;
        unsigned hp;
        void read() {
            std::cin>>active>>delivered>>acknowledged>>pending>>state>>due>>registered>>hp;
        }
    };
    static void prepare(Scenario& s,int subject,int pilot) {
        for(auto& e:s.triggers)e.armed=false;
        s.fired.clear();
        auto& a=s.actors.at(pilot);
        if(!a.active)s.action({5,{subject}});
        if(!a.active || !s.pilot_orders(a))throw std::runtime_error("Missing retail pilot "+std::to_string(pilot));
        s.prepare_aircraft(a,*s.world_);
        a.arn_collision=false;
        a.steering.visible=false;
        a.evasion.mode=0;
    }
    void history(Scenario s) {
        int event,slot,subject,pilot;
        unsigned action;
        std::cin>>event>>slot>>action>>subject>>pilot;
        Snapshot before,sent,after;
        before.read();sent.read();after.read();
        prepare(s,subject,pilot);
        auto& a=s.actors.at(pilot);
        auto& c=a.steering;
        a.orders={before.delivered,before.acknowledged,bool(before.pending)};
        a.hull=int(before.hp);c.state=before.state;
        c.next_callback=c.last_clock=before.due;
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{1000},{}});
        s.triggers.push_back({10,{pilot,0},{{0,{timer}}}});
        s.triggers.back().armed=true;
        auto check=[&](const Snapshot& row) {
            const auto& ids=s.targetRegistry();
            ++steps;
            command+=a.active!=bool(row.active) || a.orders.delivered!=row.delivered ||
                     a.orders.acknowledged!=row.acknowledged || a.orders.pending!=bool(row.pending);
            registry+=std::count(ids.begin(),ids.end(),pilot)!=row.registered;
            motion+=c.state!=row.state;
            hull+=unsigned(a.hull)!=row.hp;
            wakes+=c.next_callback!=row.due;
            listener+=!row.active?(s.fired.size()!=1 || s.fired[0]!=timer+1 || !s.triggers[timer].armed ||
                                  s.triggers[timer].due!=unsigned(before.due+1000)):!s.fired.empty();
        };
        ++posted;
        const auto& item=s.triggers.at(event).actions.at(slot);
        if(item.code!=action || item.args.at(0)!=subject)throw std::runtime_error("Incorrect action slot");
        s.action_clock_=before.due-1;
        s.action(item);
        check(sent);
        s.steer_aircraft(a,*s.world_,before.due,true);
        check(after);
    }
    static void pose(Scenario& s,int pilot,int first,int second,int when,bool locked) {
        for(int id:{pilot,first,second}) {
            auto& a=s.actors.at(id);
            auto& c=a.steering;
            if(!c.active)s.prepare_aircraft(a,*s.world_);
            for(auto& x:c.position)std::cin>>x;
            for(auto& x:c.motion.velocity)std::cin>>x;
            a.position={double(c.position[0]),double(c.position[1]),double(c.position[2])};
            c.last_clock=when;
        }
        if(locked) {
            auto& a=s.actors.at(pilot);
            // The controlled history has already passed the initial
            // takeoff. Carry its last offset, destination and timer.
            a.steering.parked=false;
            for(auto& x:a.steering.formation_offset)std::cin>>x;
            a.duel.destination=a.steering.formation_offset;
            std::cin>>a.duel.deadline;
        }
    }
    void replacement(Scenario s,bool supplied) {
        int pilot,first,second,n;
        std::cin>>pilot>>first>>second>>n;
        prepare(s,pilot,pilot);
        auto& a=s.actors.at(pilot);
        auto& c=a.steering;
        // The HUD snapshot has both supplied references active. They
        // need not have appeared at the first field of a direct launch.
        for(int id:{first,second})if(!s.actors.at(id).active)s.action({5,{id}});
        a.order=2;a.orders={6,6,false};a.target=second;
        a.epp_attack=false;
        c.command=2;c.chosen=c.reference=second;
        c.state=0;
        if(supplied)pose(s,pilot,first,second,c.next_callback,false);
        ++replaced;
        for(int index=0;index<n;++index) {
            unsigned op,hp;
            int delivered,acknowledged,flags,state;
            std::cin>>op>>delivered>>acknowledged>>flags>>state>>hp;
            const int due=c.next_callback;
            if(!index)a.hull=int(hp);
            if(op) {
                s.action_clock_=due-10+index;
                s.action({op,{pilot,first}});
            } else if(a.active) {
                c.last_clock=due;
                s.clock=double(due)/1040;
                if(a.lethal_stage==3)s.steer_crash(a,*s.world_);
                else s.steer_aircraft(a,*s.world_,due,true);
            }
            ++steps;
            command+=a.orders.delivered!=delivered || a.orders.acknowledged!=acknowledged ||
                     (a.active*2+a.orders.pending*4)!=flags;
            if(c.state!=state)std::cerr<<"replace "<<pilot<<" "<<op<<" "<<a.order<<" "<<c.state<<" "<<state<<"\n";
            other_motion+=c.state!=state;
            hull+=unsigned(a.hull)!=hp;
        }
    }
    void retention(Scenario s,bool supplied) {
        int pilot,left,right,family,code,epp;
        std::string mode;
        std::cin>>pilot>>left>>right>>family>>code>>epp>>mode;
        prepare(s,pilot,pilot);
        auto& a=s.actors.at(pilot);
        auto& c=a.steering;
        const int group=int(s.objects.size());
        s.objects.push_back({-1,0,-1,-1,false,{left,right}});
        for(int id:{left,right}) {
            s.actors.at(id).active=true;
            s.actors[id].destroyed=false;
            s.actors[id].orders={};
            s.objects.at(id).flags&=~16;
        }
        if(c.motion.family!=family)throw std::runtime_error("Pilot family mismatch");
        auto issue=[&](int cmd,int target) {
            s.action({cmd==6?2u:3u,{pilot,target}});
            a.epp_attack=epp;
        };
        issue(code,mode=="direct"?left:group);
        if(supplied)pose(s,pilot,left,right,2900,true);
        ++retained;
        for(int turn=0;turn<4;++turn) {
            int searches,delivered,acknowledged,pending,choice,state;
            std::cin>>searches>>delivered>>acknowledged>>pending>>choice>>state;
            if(!turn) {
                // Supply the PAL lock and motion after turn 36, then execute
                // the three observed callbacks across the loss boundary.
                a.orders={delivered,acknowledged,bool(pending)};
                c.command=a.order;c.reference=a.target;c.generation=a.order_generation;
                c.chosen=choice;c.state=state;
                c.command_clock=1050;
                continue;
            }
            const int when=2850+turn*50;
            if(turn==1) {
                int chosen=c.chosen,other=chosen==left?right:left;
                if(mode=="lethal")s.actors.at(chosen).orders={1,1,false};
                else if(mode=="disabled")s.objects.at(chosen).flags|=16;
                else if(mode!="active") {
                    s.actors.at(chosen).active=false;
                    if(mode=="empty")s.actors.at(other).active=false;
                    if(mode=="replace")issue(13-code,other);
                }
            }
            c.last_clock=c.next_callback=when;
            s.steer_aircraft(a,*s.world_,when,true);
            ++steps;
            command+=a.orders.delivered!=delivered || a.orders.acknowledged!=acknowledged ||
                     a.orders.pending!=bool(pending);
            search+=(c.command_clock==unsigned(when))!=bool(searches);
            locks+=c.chosen!=choice;
            if(c.state!=state)std::cerr<<"retain "<<pilot<<" "<<code<<" "<<mode<<" "<<turn<<" "<<c.state<<" "<<state<<"\n";
            other_motion+=c.state!=state;
        }
    }
    void priority(Scenario s) {
        int when,first,second;
        std::cin>>when>>first>>second;
        prepare(s,41,41);
        prepare(s,40,40);
        s.actors.at(41).steering.next_callback=first;
        s.actors.at(40).steering.next_callback=second;
        for(int i:{37,38,39})if(!s.actors.at(i).active)s.action({5,{i}});
        s.action_clock_=when;
        s.triggers.at(35).armed=true;
        s.event_first=41;s.event_second=40;
        s.fire(55);
        for(int id:{41,40}) {
            const auto& a=s.actors.at(id);
            if(!a.active || !a.orders.ready() || a.orders.delivered!=1)throw std::runtime_error("Expected paired Kill");
        }
        for(int id:{first<second?41:40,first<second?40:41}) {
            auto& a=s.actors.at(id);
            const int due=a.steering.next_callback;
            a.steering.last_clock=due;
            s.steer_aircraft(a,*s.world_,due,true);
            // Supply the PAL Inactive notification as a separate input.
            // This check isolates the pilots from the general event scan.
            if(!a.active) {
                s.action_clock_=due;
                s.actorConditionChanged(19,id);
            }
            ++steps;
        }
        ++ordered;
        const auto& a=s.actors.at(41);
        std::cerr<<"S28 "<<when<<" active "<<a.active<<" order "<<a.order<<" actor "<<a.target<<" command "<<a.orders.delivered<<"/"<<a.orders.acknowledged<<" events ";
        for(int i:s.fired)std::cerr<<i<<" ";
        std::cerr<<"\n";
        command+=s.actors.at(40).active || a.active!=(second<first) ||
                 (a.active && (a.orders.acknowledged!=6 || a.orders.pending));
    }
    static void domains(const Scenario& s) {
        for(const auto& box:s.world_->dome_domains)
            std::cout<<int(box.min.x)<<" "<<int(box.min.z)<<" "<<int(box.max.x)<<" "<<int(box.max.z)<<"\n";
    }
    void gate(Scenario s) {
        int pilot,target,due;
        unsigned action;
        std::cin>>pilot>>target>>action>>due;
        prepare(s,pilot,pilot);
        const auto& world=*s.world_;
        auto& a=s.actors.at(pilot);
        auto& b=s.actors.at(target);
        if(!b.active)s.action({5,{target}});
        if(!b.active || world.space)throw std::runtime_error("Expected urban target");
        b.steering.active=false;
        b.velocity={};
        s.action_clock_=due-1;
        s.action({action,{pilot,target}});
        ++courses;
        for(int i=0;i<6;++i) {
            auto& c=a.steering;
            steering::Vector destination,point;
            int state;
            for(auto& x:c.position)std::cin>>x;
            for(auto& x:destination)std::cin>>x;
            std::cin>>state;
            for(auto& x:point)std::cin>>x;
            a.position={double(c.position[0]),double(c.position[1]),double(c.position[2])};
            b.position={double(destination[0]),double(destination[1]),double(destination[2])};
            const int from=world.urban_region(c.position),to=world.urban_region(destination);
            const auto& gates=world.retail->gates;
            const int via=dome_route(gates,from,to,int(world.dome_domains.size()));
            c.last_clock=c.next_callback=due+50*i;
            s.steer_aircraft(a,world,c.next_callback,true);
            ++steps;
            locks+=c.chosen!=target;
            command+=a.orders.acknowledged!=(action==3?7:6) || a.orders.pending;
            // During takeoff PAL supplies a zero destination. Compare the
            // tunnel center whenever it supplies an actual tunnel course.
            const bool waypoint=via>=0 && point!=steering::Vector{};
            points+=waypoint;
            const bool mismatch=c.state!=state || c.gate_course!=(via>=0) ||
                                (waypoint && dome_corridor(gates[via])!=point);
            paths+=mismatch;
            if(mismatch)std::cerr<<"gate "<<pilot<<" "<<action<<" "<<i<<" "<<from<<" "<<to<<" "
                                 <<state<<" "<<c.state<<" "<<c.gate_course<<" "<<via<<"\n";
        }
    }
    void test(const Scenario& s) {
        std::string kind;
        while(std::cin>>kind) {
            if(kind=="replace_pose" || kind=="retain_pose")supplied_motion=true;
            if(kind=="posted")history(s);
            else if(kind=="replace" || kind=="replace_pose")replacement(s,kind=="replace_pose");
            else if(kind=="retain" || kind=="retain_pose")retention(s,kind=="retain_pose");
            else if(kind=="ordered")priority(s);
            else if(kind=="gate")gate(s);
            else throw std::runtime_error("Malformed scenario row");
            if(!std::cin)throw std::runtime_error("Incomplete scenario row");
        }
        if(!steps)throw std::runtime_error("Missing scenario input");
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if((argc!=2 && (argc!=3 || std::string(argv[2])!="--domains")) || SDL_Init(SDL_INIT_AUDIO))return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    session.field(1);
    if(argc==3) {ScenarioProbe::domains(session.scenario);return 0;}
    ScenarioProbe q;
    q.test(session.scenario);
    std::cout<<q.posted<<" posted "<<q.replaced<<" replaced "<<q.retained<<" retained "<<q.steps<<" steps "
             <<q.command<<" command "<<q.registry<<" registry "<<q.listener<<" listener "
             <<q.hull<<" hull "<<q.wakes<<" wakes "<<q.search<<" searches "<<q.locks<<" locks "
             <<q.motion<<" posted_motion "<<q.ordered<<" ordered "<<q.other_motion<<" other_motion "
             <<q.courses<<" courses "<<q.points<<" points "<<q.paths<<" paths\n";
    return q.command || (q.supplied_motion && q.other_motion) || q.paths || q.motion || q.registry || q.listener || q.hull || q.wakes || q.search || q.locks;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 2;
}
