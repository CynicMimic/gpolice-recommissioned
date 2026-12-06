#include "video_audio.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
int main(){using namespace woj::mission;int checks=0;
    // Counter/gain pairs transcribed from retained original MIPS branch bounds.
    constexpr std::array<std::array<int,2>,10> cases={{{2,0},{4,0},{5,0},{6,10},{19,149},{20,160},{83,160},{84,149},{97,10},{98,0}}};
    for(const auto& c:cases){if(pal_movie_volume(c[0]-2,100)!=c[1])throw std::runtime_error("PAL movie ramp boundary");++checks;}
    for(auto frame:{99u,100u,200u}){if(pal_movie_volume(frame,100)!=0)throw std::runtime_error("decoded tail must stay silent");++checks;}
    if(pal_movie_sample(32767,160)!=20479 || pal_movie_sample(-32768,160)!=-20480 || pal_movie_sample(-1,160)!=-1 || pal_movie_sample(32767,0)!=0)throw std::runtime_error("SPU CD signed gain");
    std::cout<<checks+4<<" movie audio boundary checks passed\n";
}
