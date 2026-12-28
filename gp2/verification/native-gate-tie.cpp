// S12 closed door and wall contacts from retail-gate-tie.py.
#include "flight_geometry.hpp"
#include "steering.hpp"
#include <filesystem>
#include <iostream>

using namespace woj::mission;
using namespace woj::mission::flight_math;

int main(int argc,char** argv) try {
    if(argc!=2) return 2;
    const std::filesystem::path assets(argv[1]);
    auto collision=load_collision(assets/"collision.bin");
    auto tables=load_steering_tables(assets/"steering.bin");
    FlightWorld world;
    world.retail=&collision;
    world.math_tables=&tables;
    world.region=1;
    world.player_model=3365;
    unsigned count=0,errors=0;
    int mode;
    CollisionVector p,v,end;
    while(std::cin>>mode) {
        if(!(std::cin>>p[0]>>p[1]>>p[2]>>v[0]>>v[1]>>v[2]>>end[0]>>end[1]>>end[2]))return 2;
        if(mode<1 || mode>3)return 2;
        collision.set_gates(-1,-1,false);
        if(mode==3)collision.set_gates(1,0,true);
        Flight f;
        f.spawn(world_vec(p,1./256),0);
        f.set_vehicle(world.player_model);
        f.collision_fields=1;
        f.velocity=world_vec(v,1040./256);
        f.step(.02,{},world);
        if(mode>=2) {
            if(mode==3)collision.set_gates(-1,-1,false);
            CollisionVector drift;
            if(!(std::cin>>drift[0]>>drift[1]>>drift[2]))return 2;
            // Keep the collision state but supply the PAL drift in place
            // of new gyro input between these two collision intervals.
            f.velocity=world_vec(drift,1040./256);
            f.step(.02,{},world);
        }
        const auto out=fixed(f.position,256);
        if(out!=end) {
            ++errors;
            std::cerr<<count<<" difference "<<out[0]-end[0]<<" "<<out[1]-end[1]<<" "<<out[2]-end[2]<<"\n";
        }
        ++count;
    }
    if(!std::cin.eof() || count!=474)return 2;
    std::cout<<count<<" contacts, "<<errors<<" differences\n";
    return errors!=0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 1;
}
