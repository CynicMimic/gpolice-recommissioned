// Original Movie 1 aircraft cannon hits on the Orion, in collision order.
#include "session.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace woj::mission;
struct Hit { int at,launch,dx,dy,dz; };
constexpr std::array hits{
    Hit{12367,12150,37824,0,-13008},
    Hit{12510,12250,-38724,0,10019},
    Hit{12529,12350,-38987,0,-8946},
    Hit{12555,12350,37468,-1558,-14546},
    Hit{12560,12350,38547,-1714,-13941},
    Hit{12572,12350,35791,-1739,-15369},
    Hit{12657,12450,-38235,-1475,11660},
    Hit{12707,12450,2333,0,39931},
    Hit{12771,12600,-37557,-4893,-12862},
    Hit{12812,12650,37485,-1302,-14537},
    Hit{12815,12650,-37017,-2576,14938},
    Hit{12818,12650,38596,-1460,-13855},
    Hit{12827,12650,35742,-1502,-15528},
    Hit{12965,12850,-35328,-1836,18671},
    Hit{13003,12700,-31233,14729,-21861},
    Hit{13006,12700,-29473,14880,-22337},
    Hit{13024,12700,-28362,14787,-22730},
    Hit{13469,13200,-31253,14663,-21800},
    Hit{13470,13200,-29437,14807,-22359},
    Hit{13487,13200,-28331,14687,-22759},
    Hit{13914,13700,-29422,15148,-22325},
    Hit{13915,13700,-31319,14992,-21663},
    Hit{13929,13700,-28279,14997,-22796},
    Hit{14343,14200,-29375,15024,-22286},
    Hit{14348,14200,-31429,14826,-21438},
    Hit{14355,14200,-28160,14826,-22886}
};

void replay(Session& session) {
    const auto& s=session.scenario;
    std::size_t seen=0;
    while(s.source_clock()<17600 && s.result==MissionResult::flying) {
        const int previous=s.source_clock();
        session.field(0);
        if(s.source_clock()<12000)continue;
        for(const auto& h:s.impacts()) {
            if(h.weapon!=FlightWeapon::cannon || h.actor_id!=18 || h.expired)continue;
            const auto& g=hits.at(seen++);
            if(g.at<previous || g.at>int(s.source_clock()) || h.age_clock!=g.at-g.launch ||
               std::lround(h.velocity.x*256/1040)!=g.dx || std::lround(h.velocity.y*256/1040)!=g.dy ||
               std::lround(h.velocity.z*256/1040)!=g.dz)
                throw std::runtime_error("Cannon mismatch near "+std::to_string(g.at));
        }
    }
    if(seen!=hits.size() || !s.actors.at(18).destroyed)
        throw std::runtime_error("Incomplete Orion cannon sequence");
}
}

int main(int argc,char** argv) try {
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    replay(session);
    std::cout<<"Movie 1 matched 26 cannon hits by field, projectile age and velocity in collision order\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
