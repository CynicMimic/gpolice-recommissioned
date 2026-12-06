#include "audio.hpp"
#include <SDL.h>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char** argv) {
    if((argc!=2 && argc!=3) || SDL_Init(SDL_INIT_AUDIO)) return 2;
    try {
        MissionAudio audio(argv[1]);
        auto mix=[&] {
            audio.player_engine(.23,.23,1);
            audio.cannon_loop(1261,.54,.54,1);
            audio.field(0);
        };
        mix();
        const auto before=audio.audible_frames;
        if(!before) throw std::runtime_error("silent baseline");
        audio.pause(true);
        for(int i=0;i<20;++i) mix();
        if(audio.audible_frames!=before) throw std::runtime_error("paused mixer advanced");
        audio.pause(false);
        mix();
        if(audio.audible_frames<=before) throw std::runtime_error("resume remained silent");
        audio.pause(true);
        const auto resumed=audio.audible_frames;
        audio.restart();
        mix();
        if(audio.audible_frames<=resumed) throw std::runtime_error("restart remained paused");
        if(argc==3) {
            audio.menu_sounds(argv[2]);
            audio.pause(true);
            audio.menu_stop();
            const auto before_move=audio.audible_frames;
            if(!audio.play("menu-move",1))throw std::runtime_error("missing menu move sound");
            audio.field(-1);
            if(audio.audible_frames<=before_move)throw std::runtime_error("pause to menu remained silent");
        }
        std::cout<<"Audio pause freezes mixing; resume and paused restart produce audio\n";
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
    SDL_Quit();
}
