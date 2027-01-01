// Feed the same accepted class 6 commands and contacts to a real mission.
// Keep the native registration, damage, action queue and event dispatcher.
#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    static int replay(Scenario s,const std::string& label,int count) {
        for(auto& event:s.triggers)event.armed=false;
        for(auto& a:s.actors)if(a.actor_class==6) {
            a.active=false;
            s.unregisterTarget(a.id);
        }
        s.fired.clear();
        s.pending_removals_.clear();
        s.placed_blasts_.clear();
        s.fields_=0;
        std::vector<int> events(s.actors.size(),-1),delivered;
        int removed=0;
        unsigned previous=0;
        for(int step=0;step<count;++step) {
            char op;
            int id,hull,value,after,active;
            unsigned field,now,when,seed,due,end;
            if(!(std::cin>>op>>field>>id>>now>>when>>seed>>hull>>value>>after>>due>>end>>active))
                throw std::runtime_error("Truncated history");
            auto& a=s.actors.at(id);
            auto require=[&](bool ok,const char* what) {
                if(!ok)throw std::runtime_error(label+" "+op+" "+std::to_string(id)+
                    " at "+std::to_string(field)+" "+what);
            };
            require(s.timedPlacement(a) && pal_clock(field)==now && field>=previous,"source");
            s.fields_=previous=field;
            s.clock=field*.02;
            s.steering_random_=seed;
            s.action_clock_.reset();
            if(op!='D')require(delivered==s.fired,"unexpected loss");
            if(op!='A' && op!='D')require(a.active && a.hull==hull,"incoming");
            switch(op) {
            case 'A': {
                require(!a.active,"duplicate appearance");
                s.action_clock_=when;
                s.action({5,{id}});
                require(a.hull==hull,"starting hull");
                // Observe the original loss subject and deadline using a
                // fresh Destroyed listener that registers a 1000-unit timer.
                int timer=int(s.triggers.size());
                s.triggers.push_back({38,{1000},{}});
                s.triggers.push_back({10,{id,0},{{0,{timer}}}});
                events[id]=timer+1;
                s.triggers.back().armed=true;
                break;
            }
            case 'K':case 'C':case 'L':
                s.action_clock_=when;
                s.action({op=='K'?7u:op=='C'?6u:27u,{id,value}});
                break;
            case 'H':case 'B':
                require(when==now,"contact time");
                s.damage(id,value,-1,false,op=='B');
                break;
            case 'D': {
                // A single field can deliver several callbacks. Check
                // each timer and the order of the full notification list.
                if(delivered.size()==s.fired.size()) {
                    require(field && !s.pending_removals_.empty() &&
                            s.pending_removals_.front().due>pal_clock(field-1),"late removal");
                    s.updatePlaced();
                }
                int event=events.at(id);
                require(event>0 && delivered.size()<s.fired.size() &&
                        s.fired[delivered.size()]==event,"listener");
                delivered.push_back(event);
                const auto& timer=s.triggers.at(event-1);
                require(timer.armed && timer.due==when+1000,"timer");
                ++removed;
                break;
            }
            default:throw std::runtime_error("Unknown operation");
            }
            require(a.active==bool(active) && (!active || a.hull==after),"hull");
            require(s.steering_random_==end,"shared stream");
            const auto& list=s.targetRegistry();
            require(std::count(list.begin(),list.end(),id)==active,"registration");
            auto pending=std::find_if(s.pending_removals_.begin(),s.pending_removals_.end(),
                [&](const auto& x){return x.actor==id;});
            require(due?(pending!=s.pending_removals_.end() && pending->due==due):
                        pending==s.pending_removals_.end(),"pending callback");
        }
        if(!s.pending_removals_.empty() || delivered!=s.fired)
            throw std::runtime_error(label+" unfinished deliveries");
        return removed;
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
    int cases=0,steps=0,removed=0,n;
    std::string label;
    while(std::cin>>label) {
        if(!(std::cin>>n) || n<1 || n>10000)return 2;
        removed+=ScenarioProbe::replay(session.scenario,label,n);
        steps+=n;
        ++cases;
    }
    std::cout<<cases<<' '<<steps<<' '<<removed<<'\n';
    return !std::cin.eof() || !cases;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
