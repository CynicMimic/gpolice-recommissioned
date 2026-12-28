// Idle road actors still use the PAL director and lookahead before stopping.
#include "session.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

struct Waiting {
    int id;
    RoadMap::Point position;
    int action;
};

static void opening(const std::filesystem::path& path,int first,unsigned seed,
                    std::initializer_list<Waiting> expected) {
    auto world=load_world(path/"world.bin");
    MissionAudio audio(path/"audio");
    Session s(world,path,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
    s.set_civilian_collisions(false);
    auto& g=s.scenario;
    auto check=[&](bool ok,const char* label) {
        if(!ok)throw std::runtime_error(s.mission_title()+" failed "+label);
    };
    for(int run=0;run<2;++run) {
        if(run)s.restart();
        for(int step=0;step<32;++step) {
            const unsigned when=first+step*120;
            for(int i=0;i<40 && g.source_clock()<when;++i)s.field(0);
            check(g.source_clock()>=when,"deadline");
            for(const auto& w:expected) {
                const auto& a=g.actors.at(w.id);
                const auto& r=a.steering.road;
                check(a.active && !a.order && r.active && !a.ground_motion_active,"road controller");
                check(r.position==w.position && r.velocity==RoadMap::Point{} && !r.speed,"stopped pose");
                check(r.interval==120 && unsigned(r.next_clock)==when+120,"next visit");
                if(!step)check(r.action==w.action,"first course");
            }
            if(!step)check(g.randomState()==seed,"first branch sequence");
        }
    }
    std::cout<<"PASS "<<s.mission_title()<<" "<<expected.size()<<" drivers, 32 visits and restart\n";
}

int main(int argc,char** argv) try {
    if(argc!=4)throw std::runtime_error("Usage: woj-road-wait-check S20 S16 S17");
    if(SDL_Init(SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    opening(argv[1],174,1843526095u,{
        {29,{6477824,749,4909056},1},{30,{6481920,749,4909056},1},
        {31,{6477824,749,4904960},1},{32,{6481920,749,4900864},1},
        {33,{6481920,749,4909056},1}});
    opening(argv[2],699,1164524275u,{{5,{4573184,36260,8050688},1}});
    opening(argv[3],455,796635164u,{
        {5,{2942975,1097,7288832},1},{11,{3909632,100,7448577},8},
        {17,{3868673,100,7526400},1}});
    SDL_Quit();
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
