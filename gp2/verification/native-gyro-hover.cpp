#include "flight.hpp"
#include "steering.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace woj::mission;

namespace {
void check(bool ok,const std::string& label) {
    if(!ok)throw std::runtime_error(label);
}

void replay(const char* file) {
    std::ifstream input(file);
    std::string line;
    unsigned count=0;
    while(std::getline(input,line)) {
        const std::string label="gyro row "+std::to_string(++count);
        std::istringstream in(line);
        int clock,command,v,pitch,pad,expected;
        bool rise;
        unsigned seed,after;
        GyroHover state,reference;
        check(bool(in>>clock>>seed>>command>>v>>state.period>>state.start>>state.strength
                   >>pitch>>pad>>rise>>after>>expected>>reference.period>>reference.start
                   >>reference.strength) && (in>>std::ws).eof(),label+" malformed");
        int result=state.update(v,command,clock,pitch,pad,rise,seed);
        check(result==expected && seed==after && state.period==reference.period &&
              state.start==reference.start && state.strength==reference.strength,label);
    }
    check(input.eof() && count,"missing or empty gyro input");
    std::cout<<count<<" gyro updates matched\n";
}
}

int main(int argc,char** argv) try {
    if(argc<2)return 2;
    const auto tables=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");
    FlightWorld world;
    world.math_tables=&tables;
    constexpr double scale=1040./256;
    for(int model:{3038,3365}) {
        Flight f;
        f.spawn({0,100000,0},0);
        f.set_vehicle(model);
        world.gyro_mode=FlightWorld::GyroMode::tracking;
        f.step(1,{},world);
        check(f.position.y==100000 && f.velocity.y==0,"tracking before first gyro call");
        world.gyro_mode=FlightWorld::GyroMode::active;
        auto tick=[&](int expected) {
            f.step(.02,{},world);
            check(f.velocity.y==scale*expected,std::to_string(model)+" expected vertical "+std::to_string(expected));
        };
        tick(0);
        tick(100);
        tick(150);
        tick(132);
        f.dock({0,100000,0},0);
        f.velocity.y=750*scale;
        tick(657);
        f.velocity.y=0;
        tick(0);
        tick(100);
        world.gyro_mode=FlightWorld::GyroMode::direct;
        f.spawn({0,100000,0},0);
        f.set_vehicle(model);
        tick(100);
        tick(150);
    }
    GyroHover state{1751,1000,27};
    unsigned seed=1;
    check(state.update(6100,-1,1000,0,64,false,seed)==6096,"rise bit overrides reverse command");
    check(state.update(-6100,-1,2752,0,0,false,seed)==-6096,"negative expired limit");
    check(state.update(0,0,1875,4096,0,false,seed)==50,"halfway through odd period");
    check(state.update(0,0,1876,-4096,0,false,seed)==-50,"after halfway");
    check(state.update(0,0,2751,0,0,false,seed)==-100 && seed==1,"last tick");
    check(state.update(-150,0,2752,0,0,false,seed)==-132 && seed==1,"damping before renewal");
    check(state.update(0,0,2753,0,0,false,seed)==0 && state.start==2753 &&
          state.period==1750+(12346&511) && state.strength==5+((12346*12345+1)&31) &&
          seed==12346*12345+1,"two draws on renewal");
    for(int i=2;i<argc;++i)replay(argv[i]);
    std::cout<<"Havoc and Venom hover checks passed\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
