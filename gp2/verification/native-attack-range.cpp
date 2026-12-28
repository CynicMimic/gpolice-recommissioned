// Attack notifications can precede any projectile hit. See docs/native-mission-scenario.md.
#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

static void require(bool ok,const char* detail) {
    if(!ok)throw std::runtime_error(detail);
}

namespace woj::mission {
struct ScenarioProbe {
    static void road(Scenario& s) {
        auto& a=s.actors.at(19);
        auto& b=s.actors.at(9);
        const auto start=a.steering.road;
        require(start.active && a.order==2 && a.target==b.id,"expected local attack order");
        const int hull=b.hull;
        for(auto& t:s.triggers)t.armed=false;
        s.fired.clear();
        auto& event=s.triggers.at(3);
        require(event.test==9 && event.args==std::vector<int>{133,9},"expected attack group");
        event.actions={{0,{3}},{0,{5}}};
        s.triggers.at(4)={23,{9,int(a.steering.profile_flags&3)},{{0,{4}}}};
        s.triggers.at(5)={38,{101},{}};
        s.activate(3);
        s.activate(4);
        // Replay one callback at a time with a stationary target. The
        // threshold uses two largest axes plus one quarter of the third.
        b.steering.active=false;
        auto visit=[&](int x,int y,int z) {
            auto& road=a.steering.road;
            road=start;
            road.previous_clock=road.next_clock=19071;
            s.clock=19080./1040;
            b.position={double(road.position[0]+x),double(road.position[1]+y),double(road.position[2]+z)};
            s.steer_road(a,b,*s.world_);
        };
        visit(10000,20000,77500);
        require(s.fired.empty(),"100000 is outside");
        visit(10000,20000,77499);
        require(s.fired==std::vector<int>{3,4} && b.hull==hull,"both attack conditions before damage");
        require(s.event_first==a.id && s.event_second==b.id && s.triggers[5].due==19172 &&
                !s.action_clock_,"participants and deadline");
        visit(9553,17181,77603);
        require(s.fired.size()==2,"rearm alone cannot report the same order twice");
        s.action({2,{a.id,b.id}},nullptr);
        visit(9553,17181,77603);
        require(s.fired==std::vector<int>{3,4,3,4},"new order with the same participants");
        s.damage(b.id,1,a.id);
        require(s.fired.size()==4 && b.hull==hull-1,"projectile repeated a driver report");
        s.triggers[3].args={s.player_id,b.id};
        s.triggers[4].args={b.id,0};
        s.damage(b.id,1,s.player_id);
        require(s.fired.size()==6 && b.hull==hull-2,"player hit did not report both conditions");
    }
    static void listen(Scenario& s,int source,int target) {
        for(auto& t:s.triggers)t.armed=false;
        s.triggers.at(3)={9,{source,target},{}};
        s.activate(3);
        s.fired.clear();
    }
    static int source(const Scenario& s) {return s.event_first;}
};
}

static void check(const std::filesystem::path& path,int source,int target,int begin,int limit) {
    auto world=load_world(path/"world.bin");
    MissionAudio audio(path/"audio");
    Session session(world,path,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
    session.set_civilian_collisions(false);
    auto& s=session.scenario;
    const bool supply=source==19;
    for(int run=0;run<2;++run) {
        if(run)session.restart();
        for(int field=0;field<begin;++field)session.field(0);
        if(supply && !run) {ScenarioProbe::road(s);continue;}
        if(!supply)ScenarioProbe::listen(s,source,target);
        const int hull=s.actors.at(target).hull;
        for(int field=begin;field<limit;++field) {
            session.field(0);
            if(std::find(s.fired.begin(),s.fired.end(),3)==s.fired.end())continue;
            require(s.actors[target].hull==hull && ScenarioProbe::source(s)==source,"first approach before hit");
            std::cout<<"PASS "<<session.mission_title()<<" "<<source<<" -> "<<target
                     <<" field "<<field+1<<" clock "<<s.source_clock()<<"\n";
            break;
        }
        require(std::find(s.fired.begin(),s.fired.end(),3)!=s.fired.end(),"no approach notification");
    }
}

static void turret() {
    unsigned seed=0;
    GroundTurret state;
    GroundTurretSpec spec;
    spec.row=1;
    bool report=true;
    state.update(spec,200,{0,0,120000},true,seed,false,&report);
    require(!report,"turret reported at the range limit");
    state.update(spec,200,{0,0,119999},true,seed,true,&report);
    require(!report,"turret reported during acquisition");
    state.burst=6;
    int gun=state.update(spec,200,{0,0,119999},true,seed,false,&report);
    require(report && gun<0,"burst rest skipped the attack callback");
    spec.row=4;
    state.update(spec,200,{0,0,10000},true,seed,false,&report);
    require(!report,"turret ignored bit 0x200");
}

static void movie(const std::filesystem::path& path) {
    auto world=load_world(path/"world.bin");
    MissionAudio audio(path/"audio");
    Session session(world,path,audio,false,{},100000,woj::display::TrafficDensity::high,1,false);
    session.set_civilian_collisions(false);
    for(int i=0;i<144;++i)session.field(0);
    require(session.scenario.fired==std::vector<int>{0,1,7,7,6,5,7,5,5},"Movie 7 before first cut");
    std::cout<<"PASS Movie 7 seven engagements before clock 3000\n";
}

int main(int argc,char** argv) try {
    if(argc!=5)throw std::runtime_error("Usage: woj-attack-range-check S20 S07 B01 M07");
    if(SDL_Init(SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    turret();
    movie(argv[4]);
    check(argv[1],19,9,880,950);
    check(argv[2],67,62,500,515);
    check(argv[3],5,4,540,900);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
