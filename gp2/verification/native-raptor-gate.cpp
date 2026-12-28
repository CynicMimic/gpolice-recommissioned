// Field-by-field comparison with retail-raptor-gate.py.
#include "flight_geometry.hpp"
#include "steering.hpp"
#include <array>
#include <filesystem>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;
using namespace woj::mission::flight_math;

int main(int argc,char** argv) try {
    if(argc!=2)return 2;
    const std::filesystem::path assets(argv[1]);
    auto collision=load_collision(assets/"collision.bin");
    auto tables=load_steering_tables(assets/"steering.bin");
    FlightWorld world;
    world.retail=&collision;
    world.math_tables=&tables;
    world.region=1;
    world.player_model=3483;
    collision.set_gates(-1,-1,false);
    unsigned count=0,differences=0;
    for(int open:{0,1})for(int x:{3370000,3380000,3390000})
        for(int heading:{16352,16384,16416,15900,16868}) {
            collision.set_gates(1,0,open);
            Flight f;
            f.spawn({double(x),3240,7290880},heading);
            f.set_vehicle(world.player_model);
            FlightInput input{};
            input.thrust=1;
            for(int field=1;field<=170;++field) {
                std::array<int,4> key;
                for(auto& n:key)if(!(std::cin>>n))return 2;
                if(key!=std::array{x,heading,open,field})return 2;
                std::array<int,9> expected;
                for(auto& n:expected)if(!(std::cin>>n))return 2;
                f.step(.02,input,world);
                const auto p=fixed(f.position,256),v=fixed(f.velocity,256./1040);
                const std::array actual{p[0],p[1],p[2],v[0],v[1],v[2],
                    f.raptor.forward_command,f.raptor.side_command,f.raptor.mode};
                if(actual!=expected) {
                    ++differences;
                    std::cerr<<x<<" "<<heading<<" "<<open<<" "<<field;
                    for(int n:actual)std::cerr<<" "<<n;
                    std::cerr<<"\n";
                }
                ++count;
            }
        }
    std::cin>>std::ws;
    if(!std::cin.eof() || count!=5100)return 2;
    std::cout<<count<<" Raptor fields, "<<differences<<" differences\n";
    return differences!=0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 1;
}
