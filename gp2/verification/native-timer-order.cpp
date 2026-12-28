// Feed the original callback sequence from retail-timer-order.py on stdin.
#include "session.hpp"
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void check(Scenario& s) {
        if(s.triggers.at(27).test!=1 || s.triggers.at(29).args.at(0)!=6)
            throw std::runtime_error("Expected Colony transmitter");
        auto reset=[&] {
            for(auto& e:s.triggers)e.armed=false;
            s.fired.clear();
        };
        auto advance=[&] {s.tick(.02,s.actors.at(s.player_id).position);};
        reset();
        auto start=s.source_clock();
        s.activate(27);
        std::size_t seen=0;
        for(int i=0;i<970;++i) {
            advance();
            while(seen<s.fired.size()) {
                int due,id;
                if(!(std::cin>>due>>id) || s.fired[seen]!=id ||
                   s.triggers[id].due!=start+due || s.source_clock()<start+due ||
                   s.source_clock()-start-due>21)
                    throw std::runtime_error("Unexpected warning callback "+std::to_string(s.fired[seen]));
                ++seen;
            }
        }
        if(seen!=5 || (std::cin>>std::ws).peek()!=EOF)
            throw std::runtime_error("Incomplete warning schedule");

        // Mixed QuickTimeRelative and TimeRelative. The first arm owns
        // the position, unless cancellation followed by a new arm moves it.
        for(int mode=0;mode<3;++mode) {
            reset();
            for(int id:{27,28,29}) {
                auto& t=s.triggers[id];
                t.test=id==28?1:38;
                t.args={id==28?1:1000};
                t.actions.clear();
            }
            s.activate(29);
            s.activate(27);
            if(mode==1)s.action({1,{29}});
            if(mode==2)s.triggers[27].actions={{1,{29}},{0,{29}}};
            s.activate(29);
            s.activate(28);
            for(int i=0;i<52;++i)advance();
            const std::vector<int> expected=mode==1?std::vector<int>{27,29,28}:std::vector<int>{29,27,28};
            if(s.fired!=expected || (mode==2 && !s.triggers[29].armed))
                throw std::runtime_error("Timer re-arm order");
        }
        std::cout<<seen<<" PAL warning callbacks and three timer ordering cases passed\n";
    }
};
}
int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)return 2;
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    const std::filesystem::path assets(argv[1]);
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    game.field(1);
    ScenarioProbe::check(game.scenario);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
