// Isolate a single action list in an imported retail scenario. The initial
// trigger, subjects and source clock come from a separate flight recording.
#include "session.hpp"
#include <iostream>

namespace woj::mission {
struct ScenarioProbe {
    static void run(Scenario s,int code,int field,int clock,unsigned seed,int first,int second) {
        for(auto& e:s.triggers)e.armed=false;
        s.fired.clear();
        s.steering_random_=seed;
        s.action_clock_=clock;
        s.fields_=field;
        s.clock=field*.02;
        s.event_first=first;
        s.event_second=second;
        s.triggers.at(code).due=clock;
        const auto before=s.actors;
        s.fire(code);
        std::cout<<code<<" "<<s.steering_random_;
        for(const auto& a:s.actors)
            if(a.active && !before.at(a.id).active && (a.actor_class==1 || a.actor_class==3))
                std::cout<<" "<<a.id<<" "<<a.steering.next_callback;
        std::cout<<" :";
        for(const auto& v:s.pending_removals_)std::cout<<" "<<v.actor<<" "<<v.due;
        std::cout<<'\n';
    }
};
}

int main(int argc,char** argv) {
    using namespace woj::mission;
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO))return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session s(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    s.field(1);
    int id,field,clock,first,second;
    unsigned seed;
    int count=0;
    while(std::cin>>id) {
        if(!(std::cin>>field>>clock>>seed>>first>>second))return 2;
        ScenarioProbe::run(s.scenario,id,field,clock,seed,first,second);
        ++count;
    }
    return count && std::cin.eof()?0:2;
}
