// Prints a mission's decoded event script: index, condition code and
// arguments, then each action code and arguments (docs/EARNED-CAMPAIGN.md).
#include "mission_files.hpp"
#include "program.hpp"
#include "world.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char** argv) {
    if(argc!=2){std::cerr<<"Usage: woj-story-dump ASSET_DIRECTORY\n";return 2;}
    const auto files=load_mission_files(argv[1]);
    const auto program=decode_program(files.script);
    std::cout<<files.title<<"\nplayer "<<program.player<<"\nweapons";for(const auto& w:files.weapon_names)std::cout<<" ["<<w<<"]";std::cout<<"\n";
    const auto world=load_world(std::filesystem::path(argv[1])/"world.bin");
    for(std::size_t r=0;r<world.regions.size();++r) {
        const auto& g=world.regions[r];
        std::cout<<"region "<<r<<" play "<<g.play_bounds.min.x<<","<<g.play_bounds.min.y<<","<<g.play_bounds.min.z<<" .. "
                 <<g.play_bounds.max.x<<","<<g.play_bounds.max.y<<","<<g.play_bounds.max.z<<"\n";
        for(const auto& gate:g.gates)std::cout<<"  gate to "<<int(gate.destination)<<" at "<<gate.location[0]<<","<<gate.location[1]<<","<<gate.location[2]
                                             <<" heading "<<gate.heading<<" flags "<<int(gate.flags)<<"\n";
    }
    for(std::size_t i=0;i<program.events.size();++i) {
        const auto& e=program.events[i];
        std::cout<<"E"<<i<<" test "<<e.test<<" (";
        for(auto a:e.args)std::cout<<' '<<a;
        std::cout<<" )\n";
        for(const auto& a:e.actions){std::cout<<"    act "<<a.code<<" (";for(auto x:a.args)std::cout<<' '<<x;std::cout<<" )\n";}
    }
}
