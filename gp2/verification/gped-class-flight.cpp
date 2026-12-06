// Flight state sampled from the public mission Session after authored actions.
#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char** argv) try {
    if(argc<3)return 2;
    SDL_Init(SDL_INIT_AUDIO);
    const std::filesystem::path assets(argv[1]);
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    std::cout<<"field,id,class,live,order,target,road,road_target,epp,selector,x,y,z,lap,lap_time,timed,special5\n";
    for(int field=1;field<=1000;++field) {
        session.field(0);
        if(field%50!=25)continue;
        for(int arg=2;arg<argc;++arg) {
            const auto& a=session.scenario.actors.at(std::stoi(argv[arg]));
            const auto& s=session.scenario;
            std::cout<<field<<','<<a.id<<','<<a.actor_class<<','<<a.active<<','<<a.order<<','<<a.target<<','
                     <<a.ground_mode<<','<<a.ground_target<<','<<a.epp_attack<<','<<a.attack_side_selector
                     <<','<<int(a.position.x)<<','<<int(a.position.y)<<','<<int(a.position.z)<<','<<s.lap_mode
                     <<','<<s.last_lap<<','<<s.timed_mission<<','<<s.special_five<<'\n';
        }
    }
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
