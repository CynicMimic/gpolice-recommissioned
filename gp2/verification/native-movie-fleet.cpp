// SCES-01625. Both movies run from the initial field with no input.
#include "session.hpp"
#include "aircraft_death.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>

namespace {
using namespace woj::mission;

void lethal() {
    for(int role:{14,15})for(int type:{132,144,153,169,163})for(unsigned seed=0;seed<128;++seed) {
        auto state=seed;
        const bool fall=steering::aircraft_lethal_falls(role,type,false,state);
        const unsigned next=type==163?seed:seed*12345u+1;
        if(state!=next || fall!=(type!=163 && (role==14 || (next&1023)>=300)))
            throw std::runtime_error("Wrong urban aircraft lethal choice");
    }
}

struct Launch { int clock,target,x,y,z; FlightWeapon weapon; };
constexpr std::array openings{
    Launch{3200,18,953945,36875,2187249,FlightWeapon::cannon},
    Launch{3200,18,951509,31126,2182870,FlightWeapon::laser},
    Launch{3400,17,949868,36875,2178109,FlightWeapon::cannon},
    Launch{3600,18,951573,31126,2183028,FlightWeapon::laser},
    Launch{3800,18,954125,36875,2187373,FlightWeapon::cannon},
    Launch{4050,18,948358,40349,2184571,FlightWeapon::laser},
    Launch{4250,15,965879,40044,2179162,FlightWeapon::laser},
    Launch{4450,17,949803,36875,2178319,FlightWeapon::cannon},
    Launch{4450,17,963595,40044,2174368,FlightWeapon::laser}
};

void targets(const Scenario& s,int previous,std::size_t& shots) {
    for(const auto& r:s.rounds()) {
        if(r.shooter!=53 || r.launch_clock<=previous || r.launch_clock>4450)continue;
        const auto& g=openings.at(shots++);
        const auto launch=std::find_if(s.roundLaunches().begin(),s.roundLaunches().end(),[&](const auto& l) {
            return l.clock==g.clock && !l.turret && l.weapon==g.weapon &&
                   l.position.x==g.x && l.position.y==g.y && l.position.z==g.z;
        });
        if(r.launch_clock!=g.clock || r.paired_target!=g.target || r.weapon!=g.weapon ||
           launch==s.roundLaunches().end())
            throw std::runtime_error("Movie 7 transport shot at "+std::to_string(r.launch_clock));
    }
}

void roll(const Scenario& s,int now) {
    const auto& a=s.actors.at(18);
    const bool gone=now>=17600;
    const bool released=std::find(s.fired.begin(),s.fired.end(),18)!=s.fired.end();
    if(a.active==gone || a.destroyed!=gone || released!=gone)
        throw std::runtime_error("Movie 1 loss or release at "+std::to_string(now));
    if(gone)return;
    if(now<12600) {
        if(a.hull!=-178 || a.lethal_stage!=1)throw std::runtime_error("Missing pending lethal order");
    } else if(now<12650) {
        if(a.lethal_clock!=12600 || a.steering.state!=22)throw std::runtime_error("Missing roll decision");
    } else if(a.steering.state!=26 || a.death_until!=17600 || !a.steering.crash.active) {
        throw std::runtime_error("Missing active roll");
    }
}

void movie(const std::filesystem::path& assets,bool first) {
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    const auto& s=session.scenario;
    std::size_t shots=0;
    for(int field=1;field<=5000;++field) {
        const int previous=s.source_clock();
        session.field(0);
        const int now=s.source_clock();
        if(first && now>=12582 && previous<17600)roll(s,now);
        if(!first && now>=3200 && previous<4450)targets(s,previous,shots);
        if(s.result!=MissionResult::flying) {
            if(s.result!=MissionResult::success || s.cinematic_end_clock!=(first?26000:30000) ||
               (!first && shots!=openings.size()))throw std::runtime_error("Incomplete movie");
            return;
        }
    }
    throw std::runtime_error("Movie timed out");
}
}

int main(int argc,char** argv) try {
    if(argc!=3 || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    lethal();
    movie(argv[1],true);
    movie(argv[2],false);
    std::cout<<"1280 lethal choices, Movie 1 roll through 17600 and nine Movie 7 shots matched\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
