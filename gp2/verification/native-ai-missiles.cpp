// PAL SCES-01625. Mining Platform, no buttons from the tracking camera.
#include "session.hpp"
#include "explosive_effects.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
using steering::Vector;

static void require(bool ok,const char* why) {
    if(!ok)throw std::runtime_error(why);
}

static void selector(const SteeringTables& tables) {
    steering::Guns g;
    g.skill=3;g.missiles=1;g.secondary_ready_at=5000;g.ready_at=9000;
    steering::DuelPilot pilot;
    pilot.orientation=steering::heading_matrix(tables,0);
    auto lock=[&](int range,int when=5000) {
        return steering::guided_lock(tables,g,pilot,{0,0,range},when);
    };
    for(int i=0;i<16;++i) {
        g.profile=0x1003|(i<<4);
        require(steering::guided_type(g.profile)==(i==5?1:i==6?11:0),"secondary mapping");
        if(i!=5 && i!=6) {require(!lock(90000),"other secondary");continue;}
        require(!lock(40000) && lock(40001) && lock(149999) && !lock(150000),"range endpoints");
        require(!lock(90000,4999) && !lock(-90000),"deadline and rear arc");
        g.skill=2;require(!lock(90000),"skill");g.skill=3;
        g.missiles=0;require(!lock(90000),"empty magazine");g.missiles=1;
    }
}

static Vector location(Vec3 p) {
    return {int(std::floor(p.x)),int(std::floor(p.y)),int(std::floor(p.z))};
}
static Vector velocity(Vec3 p) {
    return {int(p.x*256/1040),int(p.y*256/1040),int(p.z*256/1040)};
}

int main(int argc,char** argv) try {
    require(argc==2,"usage: woj-ai-missiles-check STORY_28_ASSETS");
    const std::filesystem::path assets=argv[1];
    selector(load_steering_tables(assets/"steering.bin"));
    require(SDL_Init(SDL_INIT_AUDIO)==0,"SDL audio");
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
    session.set_civilian_collisions(false);
    auto& s=session.scenario;
    int fired=0,turns=0,hits=0,expired=0;
    for(int field=0;field<990;++field) {
        session.field(0);
        for(const auto& m:s.rounds()) {
            if(m.shooter!=71 || m.weapon!=FlightWeapon::missile)continue;
            const bool second=m.launch_clock==16265;
            require(second || m.launch_clock==8465,"unexpected missile deadline");
            require(m.type==11 && m.damage==900 && m.paired_target==64 && m.guide_period==100,"paired missile");
            require(m.age_clock+std::lround(m.remaining*1040)==4000,"NPC lifetime");
            const auto& g=s.actors.at(71).guns;
            require(g.missiles==(second?18:19) && g.secondary_ready_at==m.launch_clock+5000,"secondary reload");
            if(m.age_clock<100) {
                fired|=second?2:1;
                require(velocity(m.velocity)==(second?Vector{-4364,-1268,9150}:Vector{-8108,-2624,-10004}),"launch velocity");
            }
            if(m.age_clock<700)require(m.phase==1,"early ignition");
            else if(m.age_clock<800)require(m.phase==2,"ignition callback");
            else if(m.age_clock<900) {
                turns|=second?2:1;
                require(m.phase==3 && velocity(m.velocity)==(second?Vector{-3719,-1401,10257}:Vector{-6382,-3179,-8377}),"first turn");
            }
        }
        for(const auto& hit:s.impacts()) {
            if(hit.weapon!=FlightWeapon::missile || hit.type!=11)continue;
            if(hit.expired) {
                require(hit.age_clock==4000 && location(hit.position)==Vector{549340,-256197,369574},"second expiry");
                ++expired;continue;
            }
            require(hit.actor_id==64 && hit.age_clock==3044 && location(hit.position)==Vector{513507,-206976,373169},"first hit");
            require(hit.contact_roll==24713 && s.randomState()==17293449,"actor effect RNG");
            std::vector<MeshEffect> fx;
            explosive_contact_effects(fx,hit,0,{},[]{return 0;});
            require(!fx.empty() && fx.front().end_scale==377,"ring scale");
            ++hits;
        }
    }
    require(fired==3 && turns==3 && hits==1 && expired==1,"incomplete pursuit");
    std::cout<<"PASS guided selectors, two launches and turns, one paired hit, ring and one expiry\n";
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
