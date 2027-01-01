// PAL Movie 1 row-5 launches. The first round expires without a contact.
#include "session.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace woj::mission;
struct Launch { int when,x,y,z,dx,dy,dz,partner,hit; };
constexpr std::array original{
    Launch{1327,1257720,3248,1252189,8770,28439,3759,78,0},
    Launch{1427,1257452,2370,1251614,-13197,-3443,-26725,78,1524},
    Launch{1927,1257804,2364,1251439,-13483,-3443,-26578,78,2023},
    Launch{2027,1257447,2363,1251619,-13483,-3443,-26578,78,2125},
    Launch{2527,1257702,2428,1252772,-1105,-1429,29941,80,2761},
    Launch{2627,1258102,2428,1252787,-1105,-1429,29941,80,2861},
    Launch{3127,1258470,2391,1251694,17098,-2571,-24515,82,3217},
    Launch{3227,1258134,2391,1251462,16832,-2571,-24705,82,3314},
    Launch{3727,1258465,2391,1251688,16832,-2571,-24705,82,3817},
    Launch{3827,1258134,2391,1251462,16832,-2571,-24705,82,3914},
    Launch{4327,1257963,2411,1252811,10167,-1978,28156,81,4601},
    Launch{4427,1258339,2410,1252676,10167,-1978,28156,81,4702},
    Launch{4927,1257963,2410,1252811,10167,-1978,28156,81,5201},
    Launch{5027,1258339,2411,1252676,10167,-1978,28156,81,5302},
    Launch{5527,1257797,2363,1251440,-13726,-3443,-26454,78,5624},
    Launch{5627,1257442,2363,1251624,-13726,-3443,-26454,78,5725},
    Launch{6127,1258451,2391,1251671,16029,-2571,-25227,21,6217},
    Launch{6227,1257732,2783,1251595,300,10151,-28226,21,6391},
    Launch{6727,1258127,2546,1251492,43,2299,-29918,21,6880},
    Launch{6827,1257727,2456,1251470,43,-550,-29999,21,6980},
    Launch{7327,1258127,2510,1251482,43,1149,-29984,21,7480},
    Launch{7427,1257727,2510,1251482,43,1149,-29984,21,7580},
    Launch{7927,1258127,2510,1251482,43,1149,-29984,21,8080},
    Launch{8027,1257727,2510,1251482,43,1149,-29984,21,8180},
};

void movie(Session& s) {
    std::size_t index=0,contact=1;
    int exact=0;
    for(int field=1;field<=410;++field) {
        const int previous=s.scenario.source_clock();
        s.field(0);
        const int now=s.scenario.source_clock();
        for(const auto& l:s.scenario.roundLaunches())if(l.weapon==FlightWeapon::missile && l.turret) {
            const auto& p=original.at(index++);
            const auto& rounds=s.scenario.rounds();
            const auto r=std::find_if(rounds.begin(),rounds.end(),[&](const auto& a){
                return a.shooter==20 && a.launch_clock==l.clock;
            });
            if(r==rounds.end() || r->type!=5 || l.clock!=p.when || r->paired_target!=p.partner ||
               l.position.x!=p.x || l.position.z!=p.z || std::abs(l.position.y-p.y)>5 ||
               std::lround(r->velocity.x*256/1040)!=p.dx ||
               std::lround(r->velocity.y*256/1040)!=p.dy ||
               std::lround(r->velocity.z*256/1040)!=p.dz)
                throw std::runtime_error("Launch mismatch at "+std::to_string(l.clock));
            exact+=l.position.y==p.y;
        }
        for(const auto& h:s.scenario.impacts())if(!h.expired && h.weapon==FlightWeapon::missile) {
            const auto& p=original.at(contact++);
            const int target=p.hit==6217?-1:p.partner;
            const bool ring=target>=0 && p.hit!=6391;
            if(h.type!=5 || h.age_clock!=p.hit-p.when || p.hit<previous || p.hit>now ||
               h.actor_id!=target || (h.contact_roll>=0)!=ring)
                throw std::runtime_error("Contact mismatch near "+std::to_string(now));
        }
    }
    if(index!=original.size() || contact!=index || exact<18)
        throw std::runtime_error("Incomplete Movie 1 launcher sequence");
    std::cout<<index<<" launches, "<<contact-1<<" contacts, "<<exact<<" exact origins\n";
}

void poses(const SteeringTables& tables) {
    int n=0;
    auto read=[](auto& values) {for(auto& x:values)std::cin>>x;};
    for(;;) {
        steering::Vector p,f;
        if(!(std::cin>>p[0]))break;
        std::cin>>p[1]>>p[2];
        read(f);
        int heading,yaw,pitch,second;
        std::cin>>heading>>yaw>>pitch>>second;
        TurretMount expected;
        read(expected.position);
        read(expected.pivot);
        read(expected.basis);
        if(!std::cin)throw std::runtime_error("Incomplete launcher pose");
        const auto m=ground_turret_mount(tables,ground_turrets(124)[0],p,
            steering::heading_matrix(tables,heading),yaw,pitch,second,f);
        if(m.position!=expected.position || m.pivot!=expected.pivot || m.basis!=expected.basis)
            throw std::runtime_error("Launcher pose mismatch at "+std::to_string(n));
        ++n;
    }
    if(n!=1024)throw std::runtime_error("Expected 1024 poses");
    std::cout<<n<<" original attachment transforms matched\n";
}
}

int main(int argc,char** argv) try {
    if((argc!=2 && argc!=3) || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    const std::filesystem::path assets=argv[1];
    if(argc==3) {
        if(std::string(argv[2])!="--rows")return 2;
        poses(load_steering_tables(assets/"steering.bin"));
    }
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session s(world,assets,audio,false);
    movie(s);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
