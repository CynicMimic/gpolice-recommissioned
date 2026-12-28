// Original Movie1's retained scheduler deadlines, not a full movie fidelity test.
#include "mission_files.hpp"
#include "session.hpp"
#include <iostream>
#include <algorithm>
using namespace woj::mission;
int main(int argc,char**argv)try {
    if(argc!=2)return 2;
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    const auto& scenario=session.scenario;
    int first_scene=0,end_action=0,ended=0;
    for(int f=1;f<=2100;++f) {
        session.field(0);
        if(f==800 && (scenario.actors.at(18).destroyed ||
                      std::find(scenario.fired.begin(),scenario.fired.end(),18)!=scenario.fired.end()))
            throw std::runtime_error("Fighters released before Orion roll ends");
        if(f==1094) {
            const auto camera=scenario.scriptedView();
            // PAL turret eye stays at least 300 above the source.
            if(!camera || camera->eye.y<scenario.actors.at(8).position.y+300 ||
               std::abs(camera->eye.y+32468)>8)throw std::runtime_error("Turret camera below road");
        }
        if(!first_scene && std::find(scenario.fired.begin(),scenario.fired.end(),16)!=scenario.fired.end())first_scene=f;
        if(!end_action && scenario.cinematic_end_clock>=0)end_action=f;
        if(scenario.result==MissionResult::success) {ended=f;break;}
    }
    const auto& fired=scenario.fired;
    const auto retarget=std::find(fired.begin(),fired.end(),26);
    if(retarget==fired.end() || std::find(retarget,fired.end(),28)==fired.end())
        throw std::runtime_error("Gunboat did not destroy its first target before the last cut");
    // Original retained Movie1 RAM: event16 timer at12000; event19 at26000.
    if(first_scene!=577 || end_action!=1250 || ended!=1972)throw std::runtime_error("Movie1 timer deadlines diverged: "+std::to_string(first_scene)+" / "+std::to_string(end_action)+" / "+std::to_string(ended));
    std::cout<<"Movie1 event16 at12000ticks (field577), End at26000 (1250), scene exit at41000 (1972)\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
