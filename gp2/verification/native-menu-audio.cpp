// Mix the real private PCM through the same SDL queue boundary used by play.
#include "audio.hpp"
#include <SDL.h>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>
static std::vector<std::int16_t> queued;
extern "C" int __wrap_SDL_QueueAudio(SDL_AudioDeviceID,const void* data,Uint32 bytes) {
    const auto* samples=static_cast<const std::int16_t*>(data);
    queued.insert(queued.end(),samples,samples+bytes/2);return 0;
}
static int checks=0;
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);++checks;}
bool audible(){for(auto x:queued)if(x)return true;return false;}
int main(int argc,char** argv)try {
    if(argc!=3)throw std::runtime_error("usage: menu-audio MISSION_ASSETS MENU_ASSETS");
    if(SDL_Init(SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    {
        woj::mission::MissionAudio audio(std::filesystem::path(argv[1])/"audio");const std::filesystem::path menu=argv[2];
        audio.menu_sounds(menu/"audio");
        auto fields=[&](int count){queued.clear();for(int i=0;i<count;++i)audio.field(-1);};
        audio.levels(0,0,0,1);audio.menu_track(menu/"audio/music--1.pcm",true);audio.play("menu-select",1);audio.play("briefing",1,true);fields(60);
        check(!audible(),"all three volume zero values must silence output");
        audio.levels(5,0,0,1);fields(60);check(audible(),"music control restores the theme");
        audio.menu_stop();audio.levels(0,6,0,1);audio.play("menu-select",1);fields(25);check(audible(),"SFX control restores menu selection");
        audio.menu_stop();audio.levels(0,0,5,1);audio.play("briefing",1,true);fields(100);check(audible(),"speech control restores briefing narration");
        audio.menu_stop();audio.levels(5,6,5,0);audio.menu_track(menu/"audio/music--1.pcm",true);fields(100);
        bool mono=true;for(std::size_t i=0;i+1<queued.size();i+=2)mono=mono && queued[i]==queued[i+1];check(mono && audible(),"mono mode must fold output channels");
        audio.menu_track(menu/"audio/music--1.pcm",true);audio.levels(5,6,5,1);fields(100);const auto stereo=queued;
        audio.menu_track(menu/"audio/music--1.pcm",true);audio.levels(5,6,5,2);fields(100);
        check(queued==stereo,"Dolby preserves stereo for original single-sample resources");
        audio.menu_stop();fields(20);check(!audible(),"leaving Database music list stops the track");
        audio.menu_track(menu/"audio/music-0.pcm",false);fields(20000);check(audible(),"Database track plays");fields(100);check(!audible(),"Database track ends instead of looping");
        audio.menu_track(menu/"audio/music-0.pcm",false);fields(100);check(audible(),"selecting a finished track restarts it");
        audio.leave_menu();fields(20);check(!audible(),"leaving menu releases its track");
    }
    SDL_Quit();std::cout<<checks<<" menu audio checks passed\n";return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';SDL_Quit();return 1;}
