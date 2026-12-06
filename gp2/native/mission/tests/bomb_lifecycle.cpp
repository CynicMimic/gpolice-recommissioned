#include "flight.hpp"
#include "steering.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv) {
    if(argc!=2)return 2;
    const auto tables=load_steering_tables(argv[1]);
    for(const auto model:{3038,953}) {
        Flight f;f.spawn({0,100000,0},0);f.set_vehicle(model);
        f.inventory.slots.fill(0);f.inventory.slots[3]=1;f.inventory.secondary=3;
        FlightWorld world;world.math_tables=&tables;world.player_model=model;world.space=model==953;
        world.weapon_assets.missiles[11]={}; // select the complete player weapon controller
        f.armament.clock=2000;
        FlightInput input;input.secondary_fire=true;
        f.step(.02,input,world);
        if(f.projectiles.size()!=1 || f.projectiles[0].weapon!=FlightWeapon::bomb)
            throw std::runtime_error("Expected one bomb/mine launch");
        f.step(30,{},world);
        if(f.projectiles.size()!=1 || !f.impacts.empty())
            throw std::runtime_error("Bomb/mine expired at an animation interval");
        const auto p=f.projectiles[0].position;
        world.targets.push_back({19,p,5000,true});
        f.step(.02,{},world);
        if(!f.projectiles.empty() || f.impacts.size()!=1 || f.impacts[0].expired)
            throw std::runtime_error("Persistent bomb/mine did not terminate on contact");
    }
    for(int slot:{4,11}) {
        Flight f;f.spawn({0,100000,0},0);f.set_vehicle(3038);
        f.inventory.slots.fill(0);f.inventory.slots[slot]=slot==4?5:1;f.inventory.secondary=slot;
        FlightWorld world;world.weapon_assets.missiles[11]={};
        f.armament.clock=5000;
        FlightInput input;input.secondary_fire=true;
        f.step(.02,input,world);
        if(f.projectiles.size()!=1 || f.projectiles[0].weapon!=FlightWeapon::epp)
            throw std::runtime_error("Expected EPP launch");
        f.step(2,{},world);
        if(f.projectiles.size()!=1 || !f.impacts.empty())
            throw std::runtime_error("EPP expired at collision-query duration");
        f.step(2,{},world);
        if(!f.projectiles.empty() || f.impacts.size()!=1 || !f.impacts[0].expired)
            throw std::runtime_error("EPP did not expire at4000 clocks");
    }
    std::cout << "Public bomb/mine launch, 30-second persistence and contact passed\n";
}
