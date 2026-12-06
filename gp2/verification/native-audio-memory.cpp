// Deterministic mixer comparison: no display, device, card or player settings.
// Link with either frozen or current audio.cpp/music.cpp and the matching headers.
#include "audio.hpp"
#include <SDL.h>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <fstream>
#include <sys/resource.h>
static uint64_t pcm_hash=UINT64_C(14695981039346656037),pcm_bytes;
extern "C" SDL_AudioDeviceID SDL_OpenAudioDevice(const char*,int,const SDL_AudioSpec*,SDL_AudioSpec*,int){return 1;}
extern "C" void SDL_CloseAudioDevice(SDL_AudioDeviceID){}
extern "C" void SDL_PauseAudioDevice(SDL_AudioDeviceID,int){}
extern "C" void SDL_ClearQueuedAudio(SDL_AudioDeviceID){}
extern "C" Uint32 SDL_GetQueuedAudioSize(SDL_AudioDeviceID){return 0;}
extern "C" int SDL_QueueAudio(SDL_AudioDeviceID,const void *data,Uint32 size){
    const auto *p=static_cast<const unsigned char *>(data);
    for(Uint32 i=0;i<size;i++)pcm_hash=(pcm_hash^p[i])*UINT64_C(1099511628211);
    pcm_bytes+=size;return 0;
}
static double cpu(){rusage r{};getrusage(RUSAGE_SELF,&r);return r.ru_utime.tv_sec+r.ru_stime.tv_sec+(r.ru_utime.tv_usec+r.ru_stime.tv_usec)/1e6;}
static long anonymous_kib(){std::ifstream in("/proc/self/smaps_rollup");std::string line;while(std::getline(in,line))if(line.rfind("Anonymous:",0)==0)return std::stol(line.substr(10));return -1;}
int main(int argc,char **argv){
    if(argc!=2)return 2;
    try{
        double start=cpu();woj::mission::MissionAudio audio(argv[1]);double loaded=cpu();
        long anonymous_loaded=anonymous_kib();
        for(int field=0;field<12000;field++){
            audio.player_engine(.23,.37,1+(field%7)*.01);
            audio.cannon_loop(1261,.54,.31,1);
            if(field%800==0)audio.play("engine",.17,true,.9);
            if(field==2500)audio.pause(true);
            if(field==2520)audio.pause(false);
            if(field==6000)audio.restart();
            audio.field(field%3000<2000?0:-1);
        }
        double end=cpu();rusage r{};getrusage(RUSAGE_SELF,&r);
        std::cout<<"{\"hash\":"<<pcm_hash<<",\"bytes\":"<<pcm_bytes<<",\"load_cpu_s\":"<<loaded-start
                 <<",\"mix_cpu_s\":"<<end-loaded<<",\"max_rss_kib\":"<<r.ru_maxrss
                 <<",\"anonymous_loaded_kib\":"<<anonymous_loaded<<",\"anonymous_final_kib\":"<<anonymous_kib()<<"}\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
