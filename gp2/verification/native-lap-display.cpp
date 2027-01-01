// stdin from retail-lap-display.py. Supply the 4867.bin paths in bonus then story order.
#include "session.hpp"
#include "lap_display.hpp"
#include <array>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void check(Scenario& s) {
        const auto special=[&](unsigned now,int mode) {
            s.action_clock_=now;
            s.action({20,{mode}});
            if(s.special_mode!=mode)throw std::runtime_error("Special mode");
        };
        special(0,1);
        if(s.lap_mode!=1 || s.lap_target!=105000)throw std::runtime_error("Idle lap");
        special(1351,2);
        if(s.lap_mode!=2 || s.lap_start!=1351)throw std::runtime_error("Running lap");
        special(2400,3);
        if(s.lap_mode!=1 || s.lap_start!=2400 || s.best_lap!=1049 || s.last_lap!=1049)
            throw std::runtime_error("First lap");
        special(3800,3);
        if(s.lap_start!=3800 || s.best_lap!=1049 || s.last_lap!=1400)
            throw std::runtime_error("Slower lap");
        special(4800,3);
        if(s.lap_start!=4800 || s.best_lap!=1000 || s.last_lap!=1000)
            throw std::runtime_error("Faster lap");
        special(5000,4);
        special(5050,5);
        if(s.lap_mode!=1 || !s.timed_mission || s.timed_start!=5000 || !s.special_five)
            throw std::runtime_error("Other Special actions");
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=46)return 2;
    std::array<unsigned,46> targets{},seen{};
    for(int n=1;n<argc;++n) {
        std::ifstream script(argv[n],std::ios::binary);
        if(!script)throw std::runtime_error("Cannot open script");
        const MissionBytes bytes(std::istreambuf_iterator<char>(script),{});
        targets[n]=lap_target_clock(decode_program(bytes).events);
    }
    int n,mode;
    std::uint32_t start,best,last,now;
    int rows=0;
    while((std::cin>>std::ws).peek()!=EOF) {
        if(!(std::cin>>n>>mode>>start>>best>>last>>now) || n<1 || n>15 || !targets[n])
            throw std::runtime_error("Missing stock deadline or invalid input");
        ++seen[n];
        lap_display(n==15,mode,now,start,best,last,targets[n],
            [&](int x,int y,int r,int g,int b,std::string_view title,std::string_view value) {
                std::string expected,label(title);
                std::replace(label.begin(),label.end(),' ','_');
                std::ostringstream actual;
                actual<<x<<','<<y<<','<<r<<','<<g<<','<<b<<','<<label<<','<<(value.empty()?"_":value);
                if(!(std::cin>>expected) || expected!=actual.str())
                    throw std::runtime_error("B"+std::to_string(n)+" expected "+expected+" got "+actual.str());
                ++rows;
            });
    }
    if(rows!=432)throw std::runtime_error("Incomplete PAL capture");
    for(n=1;n<argc;++n)
        if(seen[n]!=(targets[n]?18:0))throw std::runtime_error("Missing or extra stock lap script");
    lap_display(false,0,1234,0,0,0,0,[](auto...){throw std::runtime_error("Ordinary HUD");});
    std::vector<Event> custom(3);
    custom[0].actions={{20,{2}},{0,{1}},{0,{2}}};
    custom[1].test=38;
    custom[1].args={12345};
    if(lap_target_clock(custom)!=12345)throw std::runtime_error("QuickTimeRelative");
    custom[2].test=1;
    custom[2].args={12};
    if(lap_target_clock(custom))throw std::runtime_error("Ambiguous timer");
    custom[1].args={12000};
    if(lap_target_clock(custom)!=12000)throw std::runtime_error("Matching timers");
    custom[0].actions={{20,{1}},{0,{1}}};
    if(lap_target_clock(custom))throw std::runtime_error("Non-start timer");
    custom[0].actions={{20,{2}},{0,{-1}},{0,{7}}};
    if(lap_target_clock(custom))throw std::runtime_error("Invalid timer");
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    const auto assets=std::filesystem::path(argv[2]).parent_path();
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    game.field(1);
    ScenarioProbe::check(game.scenario);
    std::cout<<rows<<" PAL rows, 45 scripts, five custom timer cases and lap transitions passed\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
