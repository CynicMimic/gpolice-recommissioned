#include "flight.hpp"
#include "steering.hpp"
#include "collision.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace woj::mission;
namespace {
void check(bool passed,const char* name) {
    if (!passed) {std::cerr<<"Failed: "<<name<<'\n';std::exit(1);}
}
void speed(double got,double expected,const char* name) {
    if (got!=expected) {
        std::cerr<<name<<": expected "<<expected<<", got "<<got<<'\n';
        std::exit(1);
    }
}
} // namespace

int main(int argc,char** argv) {
    if (argc!=2) {std::cerr<<"Usage: woj-hover-down-check STORY_1_CACHE\n";return 2;}
    const std::filesystem::path assets=argv[1];
    const auto tables=load_steering_tables(assets/"steering.bin");
    FlightWorld world;
    world.math_tables=&tables;
    constexpr double scale=1040./256;
    for (int model : {3038,3365}) {
        Flight f;
        f.spawn({0,100000,0},0);
        f.set_vehicle(model);
        FlightInput input;
        input.hover_down=true;
        f.step(.02,input,world);
        speed(f.velocity.y/scale,-100,"first GP1 descent update");
        f.step(.02,input,world);
        speed(f.velocity.y/scale,-200,"second GP1 descent update");
        f.step(2,input,world);
        speed(f.velocity.y/scale,-6096,"GP1 downward speed limit");
        input.lift=1;
        f.step(.02,input,world);
        speed(f.velocity.y/scale,-5334,"opposing hover controls damp altitude speed");
        input.thrust=1;
        f.step(.02,input,world);
        speed(f.velocity.y/scale,-5168,"opposing hover controls while thrusting");
        input={};input.hover_down=true;
        f.velocity.y=3200*scale;
        f.step(.02,input,world);
        speed(f.velocity.y/scale,-4,"GP1 descent reverses a climb");
        f.spawn({0,100000,0},0);f.set_vehicle(model);
        f.step(.4,input,world);
        const double falling=f.velocity.y;
        f.step(.02,{},world);
        check(f.velocity.y>falling && f.velocity.y<0,"releasing descent returns to normal hover");
    }

    const auto collision=load_collision(assets/"collision.bin");
    world.retail=&collision;
    FlightInput input;
    input.hover_down=true;
    for (int model : {3483,782,953}) {
        Flight f;
        f.spawn({6832128,70000,2506752},0);
        f.set_vehicle(model);
        world.player_model=model;
        if (model==3483) {
            f.raptor.mode=10; // Raptor in free fall above Story 1's landing pad
            f.step(.02,input,world);
            check(!f.raptor.contact,"airborne Raptor has ground clearance");
            speed(f.velocity.y/scale,-100,"Raptor descent uses GP1 speed");
            for (int tick=0; tick<300 && !f.raptor.contact; ++tick) f.step(.02,input,world);
            check(f.raptor.contact,"Raptor landing still detects the floor");
            Flight grounded=f;
            f.step(.02,input,world);
            grounded.step(.02,{},world);
            speed(f.velocity.y,grounded.velocity.y,"grounded Raptor ignores descent");
        } else {
            Flight baseline=f;
            f.step(.02,input,world);
            baseline.step(.02,{},world);
            check(f.velocity.y==baseline.velocity.y,"ground and space craft keep ordinary motion");
        }
    }
    std::cout<<"Havoc and Venom GP1 descent, braking, reversal and release; airborne Raptor, Rhino and Corsair passed\n";
}
