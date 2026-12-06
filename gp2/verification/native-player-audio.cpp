#include "player_engine.hpp"
#include "vehicle_raptor.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;

int main() {
    char kind;
    int count=0;
    RaptorMotion raptor;
    while(std::cin>>kind) {
        if(kind=='E') {
            int craft,drive,grade,mode,view,starting,volume,pitch,positional,sample;
            std::cin>>craft>>drive>>grade>>mode>>view>>starting>>volume>>pitch>>positional>>sample;
            const auto sound=player_engine_setting(static_cast<PlayerVehicle>(craft),drive,grade,mode,view,starting);
            if(sound.volume!=volume || sound.pitch!=pitch || sound.positional!=bool(positional)) {
                std::cerr<<"Engine case "<<count<<" expected "<<volume<<" "<<pitch<<" received "<<sound.volume<<" "<<sound.pitch<<"\n";
                return 1;
            }
        } else if(kind=='S') {
            int pad,dt,aim,rate,pitch,restart;
            std::cin>>pad>>dt>>aim>>rate>>pitch>>restart;
            raptor.clock+=dt;
            raptor.steer(pad,dt,0);
            raptor.prior_pad=pad;
            if(raptor.aim!=aim || raptor.aim_rate!=rate || raptor.servo_pitch!=pitch || raptor.servo_restart!=bool(restart)) {
                std::cerr<<"Servo case "<<count<<" expected "<<aim<<" "<<rate<<" "<<pitch<<" "<<restart
                         <<" received "<<raptor.aim<<" "<<raptor.aim_rate<<" "<<raptor.servo_pitch<<" "<<raptor.servo_restart<<"\n";
                return 1;
            }
        } else if(kind=='L') {
            int mode,phase,contact,sample,volume,pan,pitch;
            std::cin>>mode>>phase>>contact>>sample>>volume>>pan>>pitch;
            // Command() has already applied the jump/release transition at the point the PAL test enters.
            if(RaptorMotion::landing_contact(mode,phase,contact)!=bool(sample))return 1;
            if(sample && (sample!=1246 || volume!=128 || pan!=15 || pitch!=256))return 1;
        } else return 2;
        ++count;
    }
    std::cout<<count<<" PAL controller engine, torso servo and landing requests matched\n";
}
