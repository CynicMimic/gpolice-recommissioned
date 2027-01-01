// Neutral Movie 1 on the normal Session clock, SCES-01625.
#include "session.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace woj::mission;

// The Orion answers its own aggressors while stationary. The next pilot
// command arrives after these five shots.
struct Reply { int when,target,x,y,z,dx,dy,dz; FlightWeapon weapon; };
constexpr std::array replies{
    Reply{12150,13,1002050,59041,1001771,-36094,22977,55401,FlightWeapon::laser},
    Reply{12350,38,999232,44017,996409,-1387,-1270,-39957,FlightWeapon::cannon},
    Reply{12350,38,1005704,44017,1002344,-5943,-1084,-39542,FlightWeapon::cannon},
    Reply{12350,38,998922,52444,1012878,-1445,-10536,-69184,FlightWeapon::laser},
    Reply{12550,38,1005704,44017,1002344,-5980,-1058,-39537,FlightWeapon::cannon}
};

void check_reply(const Scenario& s,int previous,std::size_t& count) {
    for(const auto& r:s.rounds()) {
        if(r.shooter!=18 || r.launch_clock<=previous || r.launch_clock>12550)continue;
        const auto& g=replies.at(count++);
        const auto origin=std::find_if(s.roundLaunches().begin(),s.roundLaunches().end(),[&](const auto& l) {
            return l.clock==g.when && !l.turret && l.weapon==g.weapon &&
                   l.position.x==g.x && l.position.y==g.y && l.position.z==g.z;
        });
        if(s.actors[18].order!=0 || r.launch_clock!=g.when || r.paired_target!=g.target ||
           r.weapon!=g.weapon || origin==s.roundLaunches().end() ||
           std::lround(r.velocity.x*256/1040)!=g.dx || std::lround(r.velocity.y*256/1040)!=g.dy ||
           std::lround(r.velocity.z*256/1040)!=g.dz)
            throw std::runtime_error("Wrong transport reply at "+std::to_string(r.launch_clock));
    }
}

void replay(Session& session) {
    auto& s=session.scenario;
    std::size_t count=0;
    for(int field=1;field<=5000;++field) {
        const int previous=s.source_clock();
        session.field(0);
        if(s.source_clock()>=12000 && previous<12550)check_reply(s,previous,count);
        if(s.result!=MissionResult::flying) {
            if(s.result!=MissionResult::success || s.cinematic_end_clock!=26000 || count!=replies.size())
                throw std::runtime_error("Movie 1 ended without five initial replies");
            return;
        }
    }
    throw std::runtime_error("Movie 1 timed out");
}
}

int main(int argc,char** argv) try {
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    replay(session);
    std::cout<<"Movie 1 matched five return shots, including targets, origins and velocities\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
