// Before the first city draw the pilot's drawable is still offscreen.
#include "session.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

static void opening(const std::filesystem::path& path,int id,int first,bool chase) {
    auto world=load_world(path/"world.bin");
    MissionAudio audio(path/"audio");
    Session s(world,path,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
    s.set_civilian_collisions(false);
    for(int pass=0;pass<2;++pass) {
        if(pass)s.restart();
        s.field(0);
        auto& g=s.scenario;
        const auto& c=g.actors.at(id).steering;
        if(g.entry!=(chase?Scenario::Entry::chase:Scenario::Entry::tracking) ||
           !c.active || c.next_callback!=first)
            throw std::runtime_error("Unexpected initial pilot or deadline");
        while(g.source_clock()<unsigned(first))s.field(0);
        if(c.motion.period!=5 || c.next_callback!=first+250)
            throw std::runtime_error(s.mission_title()+" used a draw before publication");
        if(!pass)std::cout<<s.mission_title()<<" pilot "<<id<<" due "<<first
                          <<" next "<<c.next_callback<<'\n';
    }
}

int main(int argc,char** argv) try {
    if(argc!=12)throw std::runtime_error("Usage: woj-aircraft-startup-check S20 S02 S05 S06 S12 S18 S19 B08 B09 B11 B12");
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    opening(argv[1],9,100,true);
    opening(argv[2],7,100,false);
    for(int id:{16,18,8})opening(argv[3],id,100,true);
    opening(argv[4],8,100,true);
    opening(argv[5],54,100,true);
    for(int i:{6,8})opening(argv[i],30,100,true);
    for(int i:{7,9})for(int id:{18,5})opening(argv[i],id,100,true);
    opening(argv[10],5,150,true);
    opening(argv[11],6,50,true);
    for(int id:{5,8})opening(argv[11],id,150,true);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
