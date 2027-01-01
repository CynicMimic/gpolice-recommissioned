#include "destruction_effects.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)return 2;
    const auto tables=load_steering_tables(argv[1]);
    int cases=0,fires=0,glows=0,alternates=0,shared=0,visual=0;
    int origins=0,velocities=0,durations=0,models=0,finals=0;
    std::string mission;
    while(std::cin>>mission) {
        int index,n,busy,draws;
        unsigned game,fx,end_game,end_fx;
        Vec3 origin,half;
        if(!(std::cin>>index>>origin.x>>origin.y>>origin.z>>half.x>>half.y>>half.z
             >>n>>busy>>game>>fx>>end_game>>end_fx>>draws) ||
             (n!=5 && n!=10) || busy<0 || busy>35 || draws<0)
            throw std::runtime_error("Invalid placement row");
        std::vector<MeshEffect> effects(busy);
        for(auto& effect:effects)effect.budgeted=true;
        placed_blast_layers(effects,origin,half,n,74001,tables,fx,game);
        if(int(effects.size())!=std::min(35,busy+2*n))
            throw std::runtime_error("Incorrect effect pool usage");
        for(int i=0;i<n;++i) {
            steering::Vector pos,velocity;
            int delay,duration,alternate;
            if(!(std::cin>>pos[0]>>pos[1]>>pos[2]>>velocity[0]>>velocity[1]>>velocity[2]
                 >>delay>>duration>>alternate))throw std::runtime_error("Truncated burst");
            steering::next_random(game);
            const int slot=busy+i*2;
            if(slot>=35)continue;
            const auto& fire=effects.at(slot);
            if(!fire.budgeted || fire.start!=74001 || fire.delay!=delay)
                throw std::runtime_error("Invalid burst timing");
            origins+=flight_math::fixed(fire.origin)!=pos;
            velocities+=fire.velocity!=velocity;
            models+=fire.model!=(alternate?4881:4942);
            durations+=fire.duration!=duration;
            ++fires;
            alternates+=alternate;
            if(slot+1>=35)continue;
            const auto& glow=effects.at(slot+1);
            if(!glow.budgeted || glow.model!=4978 || glow.duration!=1700 ||
               glow.delay!=delay || glow.velocity!=fire.velocity ||
               flight_math::fixed(glow.origin)!=flight_math::fixed(fire.origin))
                throw std::runtime_error("Invalid paired glow");
            ++glows;
        }
        finals+=game!=end_game || fx!=end_fx;
        shared+=n;
        visual+=draws;
        ++cases;
    }
    std::cout<<cases<<" cases, "<<shared<<" speed draws, "<<visual<<" visual draws, "
             <<fires<<" fires, "<<glows<<" glows, "<<alternates<<" alternate fires\n"
             <<"Differences "<<origins<<" origins, "<<velocities<<" velocities, "
             <<durations<<" durations, "<<models<<" models, "<<finals<<" seed pairs\n";
    return !std::cin.eof() || cases!=2272 || origins || velocities || durations || models || finals;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
