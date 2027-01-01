// Drive the two S24 approaches in a single session across actual Pause and Retry inputs.
#include "session.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

int main(int argc,char** argv) try {
    if(argc!=4 || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,true);
    for(int pass=0;pass<3;++pass) {
        const bool north=pass==1;
        std::ifstream input(argv[north?3:2]);
        unsigned ticks=0,mask=0,total=0;
        std::string command;
        while(input>>command) {
            if(command!="run" || !(input>>std::dec>>ticks>>std::hex>>mask) ||
               !ticks || ticks>15338-total)throw std::runtime_error("Invalid S24 controller stream");
            if(!total && (ticks!=1 || mask!=1))throw std::runtime_error("Missing briefing");
            for(unsigned j=0;j<ticks;++j) {
                if(!total && pass) {
                    // Retry starts directly in flight. Only the first run has a briefing.
                    ++total;
                    continue;
                }
                game.field(mask);
                ++total;
            }
        }
        if(total!=15338)throw std::runtime_error("Incomplete S24 controller stream");
        const auto& events=game.scenario.fired;
        auto fired=[&](int event){return std::find(events.begin(),events.end(),event)!=events.end();};
        std::cout<<(north?"north":"south")<<" E11 "<<fired(11)<<" E15 "<<fired(15)<<" E17 "<<fired(17)<<"\n";
        if(fired(11)!=north || fired(15)==north || fired(17)!=north)
            throw std::runtime_error("Incorrect convoy or bridge event after approach");
        if(pass==2)break;
        game.field(8);
        if(game.panel.screen!=Screen::pause)throw std::runtime_error("Failed to pause");
        game.field(0,true);
        if(game.panel.screen!=Screen::flight || fired(11) || fired(15) || fired(17))
            throw std::runtime_error("Failed to retry");
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 1;
}
