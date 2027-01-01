// SCES-01625. Original world positions at 8006d960 (cannon) and
// 8006db68 (laser). Movie 1 turns across the forward arc threshold.
// Movie 3 also checks the movement probe on the following turn.
#include "session.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>

namespace {
using namespace woj::mission;
struct Shot { int when; FlightWeapon weapon; int x,y,z; };

template<std::size_t N>
void replay(const std::filesystem::path& assets,int movie,int end,const std::array<Shot,N>& expected) {
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    auto& script=session.scenario;
    std::size_t index=0;
    for(int field=1;field<=5000;++field) {
        session.field(0);
        for(const auto& r:script.roundLaunches()) {
            if(r.turret)continue;
            if(movie==1) {
                if(r.clock<expected.front().when || r.clock>expected.back().when)continue;
            } else if(std::none_of(expected.begin(),expected.end(),
                      [&](const auto& e){return r.clock==e.when;}))continue;
            if(index>=N)throw std::runtime_error("Extra round in the attack");
            const auto& e=expected[index++];
            if(r.clock!=e.when || r.weapon!=e.weapon || r.position.x!=e.x ||
               r.position.y!=e.y || r.position.z!=e.z)
                throw std::runtime_error("Wrong launch at "+std::to_string(r.clock));
        }
        if(script.result!=MissionResult::flying) {
            if(script.result!=MissionResult::success || script.cinematic_end_clock!=end || index!=N)
                throw std::runtime_error("Incomplete transport attack");
            std::cout<<"Movie "<<movie<<" matched "<<N<<" launches and ended at field "<<field<<"\n";
            return;
        }
    }
    throw std::runtime_error("Movie timed out");
}
}

int main(int argc,char** argv) try {
    if((argc!=2 && argc!=3) || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    replay(argv[1],1,26000,std::array{
        Shot{32400,FlightWeapon::cannon,1282474,26858,458450},
        Shot{32650,FlightWeapon::laser,1283770,30174,465243},
        Shot{32650,FlightWeapon::laser,1285606,20951,462205},
        Shot{32650,FlightWeapon::laser,1290856,29869,448307},
        Shot{32900,FlightWeapon::laser,1284367,20821,462997}
    });
    if(argc==3)replay(argv[2],3,59000,std::array{
        Shot{25350,FlightWeapon::laser,5301234,16220,2408464},
        Shot{30250,FlightWeapon::laser,5220891,6987,2406159},
        Shot{30450,FlightWeapon::laser,5216791,16139,2405225},
        Shot{30650,FlightWeapon::laser,5233312,15779,2411370}
    });
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
