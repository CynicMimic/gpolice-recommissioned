#include "audio.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;

int main(int argc,char** argv) {
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO))return 2;
    try {
        MissionAudio audio(argv[1]);
        auto fill=[&](int expected) {
            int accepted=0;
            while(accepted<25 && audio.play("select",.4)>0)++accepted;
            if(accepted!=expected)throw std::runtime_error("Unexpected effect capacity "+std::to_string(accepted));
        };
        fill(24);
        if(!audio.play("engine",.4,true) || !audio.play("engine",.4,true))
            throw std::runtime_error("Radio stream blocked by effects");
        for(int i=0;i<50;++i)audio.field(-1);
        fill(24);
        audio.restart();
        audio.player_engine(.23,.23,1);
        audio.cannon_loop(1261,.54,.54,1);
        audio.field(0);
        fill(22);
        audio.restart();
        for(int i=0;i<24;++i)audio.scene_loop(i,1238,.03,.03,1);
        for(int field=0;field<160;++field) {
            for(int i=0;i<24;++i)audio.scene_loop(i,1238,.03,.03,1);
            audio.field(-1);
        }
        fill(0);
        audio.pause(true);
        for(int i=0;i<10;++i)audio.field(-1);
        fill(0);
        audio.pause(false);
        for(int i=0;i<24;i+=2)audio.scene_loop(i,1238,.03,.03,1);
        audio.field(-1);
        fill(12);
        audio.silence();
        fill(24);
        std::cout<<"24 shared effect voices, separate XA, tracked loops, release, pause and restart passed\n";
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
    SDL_Quit();
}
