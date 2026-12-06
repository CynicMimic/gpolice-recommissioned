#include "../music.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char** argv) {
    if(argc!=2) return 2;
    MissionMusic music(argv[1]);
    bool heard=false;
    for(int i=0;i<150;++i) {
        std::array<double,1764> samples{};
        music.mix(samples.data(),882,19,false);
        for(auto s:samples) {
            heard|=s!=0;
            if(i>100 && s!=0) throw std::runtime_error("Cinematic soundtrack repeated after EOF");
        }
    }
    if(!heard) throw std::runtime_error("Cinematic soundtrack never played");
    music.reset();
    heard=false;
    for(int i=0;i<100;++i) {
        std::array<double,1764> samples{};
        music.mix(samples.data(),882,19,false);
        for(auto s:samples) heard|=s!=0;
    }
    if(!heard) throw std::runtime_error("Reset did not rewind cinematic soundtrack");
    std::cout<<"One-shot cinematic soundtrack ends silently and reset rewinds it\n";
}
