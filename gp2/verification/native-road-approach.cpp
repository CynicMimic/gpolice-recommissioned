// PAL OnRoad construction and the first local aircraft attack, Supply Raid.
#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

static void require(bool ok,const char* detail) {
    if(!ok)throw std::runtime_error(detail);
}

int main(int argc,char** argv) try {
    if(argc!=2)throw std::runtime_error("Usage: woj-road-approach-check S20");
    if(SDL_Init(SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    const std::filesystem::path path=argv[1];
    auto world=load_world(path/"world.bin");
    MissionAudio audio(path/"audio");
    Session session(world,path,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
    session.set_civilian_collisions(false);
    auto& s=session.scenario;
    struct Approach { int actor,first,join,x,z,interval; };
    const Approach drivers[]={
        {15,1094,8534,6095251,4907164,1209},
        {16,888,7008,6095555,4907407,1248},
        {17,174,8094,6095591,4905917,470},
        {18,174,7734,6095851,4906176,482},
        {19,174,7374,6096110,4906187,493}
    };
    for(int run=0;run<2;++run) {
        if(run)session.restart();
        session.field(0);
        for(auto d:drivers) {
            const auto& a=s.actors.at(d.actor);
            const auto& c=a.steering;
            require(a.ground_mode==30 && c.next_callback==d.first,"first OnRoad deadline");
            require(c.last_clock<=int(s.source_clock()),"body integrated into the future");
            if(a.ground_spawn_road)
                require(c.motion.velocity==steering::Vector{-6026,0,0},"missing first traverse");
            else
                require(c.position[1]==1100 && !c.motion.velocity[1],"falling spawn height");
        }
        for(int field=2;field<=1049;++field) {
            session.field(0);
            for(auto d:drivers) {
                const auto& a=s.actors[d.actor];
                const auto& c=a.steering;
                const auto& r=c.road;
                if(int(s.source_clock())<d.join-1) {
                    require(!r.active && c.last_clock<=int(s.source_clock())+1,"early handoff or body step");
                } else if(int(s.source_clock())>=d.join && int(s.source_clock())<d.join+d.interval-1) {
                    require(r.active && !a.ground_mode && r.next_clock==d.join+d.interval,"lane deadline");
                    require(r.bucket_position[0]==d.x && r.bucket_position[2]==d.z,"handoff XZ");
                    if(a.ground_spawn_road)require(r.bucket_position[1]==749,"rolling height");
                }
            }
            const auto& road=s.actors[19].steering.road;
            if(field==916)require(road.next_clock==19071,"pre-attack deadline");
            const auto attacks=std::count(s.fired.begin(),s.fired.end(),3);
            require(attacks==(field>=917?1:0),"first attack callback");
            if(field==1049)require(road.next_clock==21826 && road.speed==1571 &&
                    road.velocity==steering::Vector{0,0,1572},"horizontal target speed");
        }
    }
    std::cout<<"PASS five returns, first attack at 19071 and close following, including restart\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
