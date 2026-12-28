// Compare the shared MoveTo callbacks with retail-ship-motion.py in Story 11.
#include "session.hpp"
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void motion(Scenario& s) {
        constexpr int when=25000;
        constexpr int ids[]{18,19,20};
        for(int id:ids) {
            auto& a=s.actors.at(id);
            if(!a.active || !a.ship_section())throw std::runtime_error("expected ship at HUD");
            s.prepare_aircraft(a,*s.world_);
            auto& c=a.steering;
            c.last_clock=when;
            c.next_callback=when;
            if(c.motion.family!=4)throw std::runtime_error("ship uses wrong movement family");
        }
        int index,interval,marker,last=-1,n=0;
        while(std::cin>>index>>interval>>marker) {
            if(index<0 || index>2 || (interval!=50 && interval!=250))
                throw std::runtime_error("bad callback");
            const auto& target=s.actors.at(marker).position;
            int x,y,z;
            if(!(std::cin>>x>>y>>z) || target.x!=x || target.y!=y || target.z!=z)
                throw std::runtime_error("waypoint mismatch");
            if(marker!=last)s.action({4,{86,marker}});
            last=marker;
            auto& a=s.actors.at(ids[index]);
            a.steering.next_callback=when;
            a.steering.visible=interval==50;
            s.steer_aircraft(a,*s.world_,when,true);
            auto compare=[&](const steering::Vector& v) {
                for(int value:v) {
                    int expected;
                    if(!(std::cin>>expected) || expected!=value)
                        throw std::runtime_error("ship mismatch on callback "+std::to_string(n));
                }
            };
            compare(s.actors.at(18).steering.motion.acceleration);
            for(int id:ids)compare(s.actors.at(id).steering.motion.velocity);
            ++n;
        }
        if(!std::cin.eof() || n!=288)throw std::runtime_error("incomplete callback trace");
        std::cout<<n<<" ship callbacks matched\n";

        // The PAL fixture keeps time fixed. Separately check the integration
        // between pilot callbacks, including a negative sub-unit remainder.
        auto& middle=s.actors.at(18);
        auto& front=s.actors.at(19).steering;
        auto& rear=s.actors.at(20).steering;
        const auto origin=front.position;
        front.motion.velocity={257,-1,512};
        front.fraction={0,0,0};
        rear.motion.velocity={0,0,-256};
        const auto start=rear.position;
        rear.last_clock=when+19;
        middle.steering.next_callback=when+50;
        s.steer_aircraft(middle,*s.world_,when+50,true);
        const auto& shared=middle.steering.motion.velocity;
        if(front.position!=steering::Vector{origin[0]+50,origin[1]-1,origin[2]+100} ||
           front.fraction!=steering::Vector{50,206,0} || rear.position[2]!=start[2]-31 ||
           front.last_clock!=when+50 || rear.last_clock!=when+50 ||
           front.motion.velocity!=shared || rear.motion.velocity!=shared)
            throw std::runtime_error("section velocity backdated across a callback");
        std::cout<<"staggered section clocks matched\n";
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)return 2;
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    const std::filesystem::path assets(argv[1]);
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    game.field(1);
    ScenarioProbe::motion(game.scenario);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
