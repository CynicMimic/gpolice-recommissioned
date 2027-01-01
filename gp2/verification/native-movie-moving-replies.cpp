// European PAL Movie 3. The existing fighters keep moving while returning fire.
#include "session.hpp"
#include <array>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

namespace {
struct Reply { int clock,pilot,opponent,x,y,z,climb; };
constexpr std::array answers{
    Reply{65750,71,72,4243112,37245,2422294,555},
    Reply{65900,65,66,4243796,42413,2442772,1700}
};

void replay(Session& session) {
    const auto& s=session.scenario;
    for(const auto& ref:answers) {
        while(int(s.source_clock())<ref.clock && s.result==MissionResult::flying)session.field(0);
        const auto& pilot=s.actors.at(ref.pilot);
        const auto& opponent=s.actors.at(ref.opponent);
        if(!pilot.active || pilot.hull!=10 || pilot.order!=4 || pilot.steering.state!=4 ||
           !opponent.active || opponent.target!=ref.pilot)
            throw std::runtime_error("Wrong approach at "+std::to_string(ref.clock));
        int seen=0;
        for(const auto& r:s.roundLaunches()) {
            if(r.turret || r.clock!=ref.clock || r.weapon!=FlightWeapon::cannon)continue;
            if(r.position.x!=ref.x || r.position.y!=ref.y || r.position.z!=ref.z ||
               r.muzzle_velocity!=steering::Vector{0,ref.climb,0})
                throw std::runtime_error("Wrong moving launch at "+std::to_string(ref.clock));
            ++seen;
        }
        if(seen!=1 || pilot.guns.ready_at!=ref.clock+350)
            throw std::runtime_error("Expected one fighter reply at "+std::to_string(ref.clock));
    }
}
}

int main(int argc,char** argv) try {
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    replay(session);
    std::cout<<"Movie 3 matched two moving fighter replies at 65750 and 65900\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
