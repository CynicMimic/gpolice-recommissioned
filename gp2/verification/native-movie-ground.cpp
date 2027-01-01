// Neutral SCES-01625 Movie 1. Check launch and contact separately.
// The final phase also posts an isolated Kill with no following Attack.
#include "session.hpp"
#include "raptor_guns.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void post(Scenario& s) {
        Scenario::Trigger source;
        s.action({7,{20}},&source);
        if(!s.actors[20].active || s.actors[20].steering.command!=1)
            throw std::runtime_error("Driver did not receive the pending order");
    }
};
}

namespace {
using namespace woj::mission;
// 8002053c, 80020054 and 8001ff80 with a fresh original attachment
// hierarchy. Two shallow turns straddle the loss of the identity flag.
void mount(const SteeringTables& tables) {
    struct Step { int yaw,aim,x,y,z,dx,dy,dz; };
    const std::array sequence{
        Step{0,0,1256761,3669,1229190,0,0,16384},
        Step{80,0,1256761,3669,1229190,124,0,16384},
        Step{48,0,1256761,3669,1229190,76,0,16384},
        Step{48,256,1256761,3659,1229216,0,-404,16380},
        Step{48,0,1256761,3669,1229190,0,0,16384},
        Step{48,1024,1256761,3625,1229291,0,-1604,16304},
        Step{256,1024,1256773,3625,1229317,402,-1604,16300},
        Step{48,1024,1256763,3625,1229296,75,-1604,16304}
    };
    RaptorMotion m;
    for(const auto& row:sequence) {
        m.aim=row.aim;
        const auto body=steering::body_matrix(tables,0,0,row.yaw);
        raptor_mount_update(m,tables,body);
        steering::Matrix barrel;
        const auto at=raptor_muzzle(tables,{1257812,3174,1228803},{},body,{63,-564,0},
            m.aim,false,m.npc_body_identity,m.head_identity,&barrel);
        if(at!=steering::Vector{row.x,row.y,row.z} ||
           barrel[6]!=row.dx || barrel[7]!=row.dy || barrel[8]!=row.dz)
            throw std::runtime_error("Original Raptor mount mismatch");
    }
}

struct Gun { int when,x,y,z,dy,dz; };
constexpr std::array guns{
    Gun{6055,1256761,11765,1229190,0,40000},
    Gun{6471,1258989,8809,1229291,-3917,39807},
    Gun{6791,1256761,3613,1229316,-4893,39697},
    Gun{7111,1258989,3625,1229291,-3917,39807},
    Gun{7431,1256761,3632,1229277,-3370,39855},
    Gun{7815,1258989,3632,1229277,-3370,39855},
    Gun{8199,1256761,3632,1229277,-3370,39855}
};

struct Hit { int launch,contact,actor; bool ring=false; };
constexpr std::array missiles{
    Hit{6127,6217,-1},Hit{6227,6391,21},Hit{6727,6880,21,true},Hit{6827,6980,21,true},
    Hit{7327,7480,21,true},Hit{7427,7580,21,true},Hit{7927,8080,21,true},Hit{8027,8180,21,true}
};
constexpr std::array cannon{
    Hit{6471,6799,-1},Hit{6791,6907,20},Hit{7111,7227,20},
    Hit{7431,7547,20},Hit{7815,7931,20},Hit{8199,8315,20}
};

void replay(Session& session) {
    auto& s=session.scenario;
    std::size_t shots=0,rockets=0,contacts=0;
    for(int field=1;field<=5000;++field) {
        const int previous=s.source_clock();
        session.field(0);
        const int now=s.source_clock();
        if(now>6000 && previous<8400) {
            for(const auto& l:s.roundLaunches())if(l.weapon==FlightWeapon::cannon && !l.turret) {
                const auto& g=guns.at(shots++);
                const auto& rounds=s.rounds();
                const auto r=std::find_if(rounds.begin(),rounds.end(),[&](const auto& a){
                    return a.shooter==21 && a.launch_clock==l.clock;
                });
                if(r==rounds.end() || r->paired_target!=20 || l.clock!=g.when ||
                   l.position.x!=g.x || l.position.y!=g.y || l.position.z!=g.z ||
                   r->velocity.x!=0 || std::lround(r->velocity.y*256/1040)!=g.dy ||
                   std::lround(r->velocity.z*256/1040)!=g.dz)
                    throw std::runtime_error("Wrong Raptor shot at "+std::to_string(l.clock));
            }
            for(const auto& h:s.impacts()) {
                if(h.expired)continue;
                const bool missile=h.weapon==FlightWeapon::missile && h.type==5;
                if(!missile && h.weapon!=FlightWeapon::cannon)continue;
                const auto& hit=missile?missiles.at(rockets++):cannon.at(contacts++);
                if(hit.contact<previous || hit.contact>now || h.actor_id!=hit.actor ||
                   h.age_clock!=hit.contact-hit.launch || (h.contact_roll>=0)!=hit.ring)
                    throw std::runtime_error("Wrong contact near "+std::to_string(now));
            }
            if(now>=8000 && now<8315 && (!s.actors[20].active || s.actors[20].hull!=1))
                throw std::runtime_error("The replacement order lost the driver");
            if(now>=8315 && s.actors[20].active)throw std::runtime_error("Driver survived the last hit");
        }
        if(s.result!=MissionResult::flying) {
            if(s.result!=MissionResult::success || s.cinematic_end_clock!=26000 ||
               shots!=guns.size() || rockets!=missiles.size() || contacts!=cannon.size())
                throw std::runtime_error("Incomplete Movie 1");
            return;
        }
    }
    throw std::runtime_error("Movie 1 timed out");
}
}

int main(int argc,char** argv) try {
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    const std::filesystem::path assets=argv[1];
    mount(load_steering_tables(assets/"steering.bin"));
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    {
        Session s(world,assets,audio,false);
        replay(s);
    }
    {
        Session s(world,assets,audio,false);
        while(s.scenario.source_clock()<7600 && s.scenario.result==MissionResult::flying)s.field(0);
        ScenarioProbe::post(s.scenario);
        for(int n=0;n<5 && s.scenario.actors[20].active;++n)s.field(0);
        if(s.scenario.actors[20].active || !s.scenario.actors[20].destroyed)
            throw std::runtime_error("Driver did not acknowledge an unreplaced Kill");
    }
    std::cout<<"Movie 1 matched eight poses, seven launches, fourteen contacts and both driver orders\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
