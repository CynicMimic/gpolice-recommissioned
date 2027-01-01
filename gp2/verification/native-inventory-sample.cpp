#include "session.hpp"
#include <iostream>
#include <filesystem>
using namespace woj::mission;
int main(int argc,char**argv) {
    if(argc!=2)return 2;
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_AUDIO)!=0)return 3;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,false,{},100000,woj::display::TrafficDensity::high,1);
    const auto& inv=game.flight.inventory;
    auto snapshot=[&] {
        const auto& a=game.scenario.actors.at(game.scenario.player_id);
        std::cout<<game.fields<<' '<<static_cast<int>(game.panel.screen)<<' '<<a.model<<' '<<a.hull<<' '<<inv.primary<<' '<<inv.secondary<<' '<<inv.count;
        for(unsigned i=0;i<inv.count;++i)std::cout<<' '<<inv.slots[i];
        for(unsigned i=0;i<inv.count;++i)std::cout<<' '<<inv.capacity[i];
        std::cout<<'\n';
    };
    snapshot();
    for(int field=1;field<=300;++field){
        game.field(game.panel.screen==Screen::training && field%2?1:0);
        if(field==1 || field==15 || field==64 || field==120 || field==300)snapshot();
    }
}
