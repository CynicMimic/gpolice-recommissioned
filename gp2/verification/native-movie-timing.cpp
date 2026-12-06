// Original Movie1's retained scheduler deadlines, not a full movie fidelity test.
#include "mission_files.hpp"
#include <iostream>
#include <algorithm>
using namespace woj::mission;
int main(int argc,char**argv)try {
    if(argc!=2)return 2;
    const auto files=load_mission_files(argv[1]);
    Scenario scenario(files.script,files.objectives,files.profiles);scenario.cinematic=true;
    const auto player=scenario.actors.at(scenario.player_id).position;
    int first_scene=0,end_action=0,ended=0;
    for(int f=1;f<=2100;++f) {
        scenario.tick(.02,player);
        if(!first_scene && std::find(scenario.fired.begin(),scenario.fired.end(),16)!=scenario.fired.end())first_scene=f;
        if(!end_action && scenario.cinematic_end_clock>=0)end_action=f;
        if(scenario.result==MissionResult::success) {ended=f;break;}
    }
    // Original retained Movie1 RAM: event16 timer at12000; event19 at26000.
    if(first_scene!=577 || end_action!=1250 || ended!=1972)throw std::runtime_error("Movie1 timer deadlines diverged: "+std::to_string(first_scene)+" / "+std::to_string(end_action)+" / "+std::to_string(ended));
    std::cout<<"Movie1 event16 at12000ticks (field577), End at26000 (1250), scene exit at41000 (1972)\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
