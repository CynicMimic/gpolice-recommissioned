// Two walls at one clock, followed by the ceiling. Controlled S08 PAL vectors.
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
    world.region=2;
    world.player_model=3365;
    unsigned count=0;
    auto check=[&](CollisionVector position,CollisionVector velocity,CollisionVector expected) {
        ++count;
        Flight f;
        f.spawn(world_vec(position,1./256),0);
        f.set_vehicle(world.player_model);
        f.collision_fields=1; // next field has 21 ticks
        f.velocity=world_vec(velocity,1040./256);
        f.step(.02,{},world);
        const auto end=fixed(f.position,256);
        if(end!=expected || f.ignore_inside) {
            std::cerr<<"case "<<count<<" got "<<end[0]<<" "<<end[1]<<" "<<end[2]
                     <<" inside "<<f.ignore_inside<<"\n";
            throw std::runtime_error("hull crossed an adjacent face");
        }
    };
    check({1140722620,33296130,167644116},{148,565,208},{1140720268,33291165,167640819});
    CollisionVector p,v,end;
    while(std::cin>>p[0]) {
        if(!(std::cin>>p[1]>>p[2]>>v[0]>>v[1]>>v[2]>>end[0]>>end[1]>>end[2]))return 2;
        check(p,v,end);
    }
    if(!std::cin.eof())return 2;
    std::cout<<count<<" corner contacts matched\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 1;
}
