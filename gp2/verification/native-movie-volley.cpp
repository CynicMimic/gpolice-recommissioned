// Movie 1 fighter fire enters the Orion before the next traffic wake.
#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    // Inspect a copy at the deadline. Field-end totals alone do not
    // distinguish a contact delivered after the traffic random draw.
    static void check(Scenario s) {
        const auto shots=std::count_if(s.rounds().begin(),s.rounds().end(),[](const Scenario::Round& r) {
            return r.weapon==FlightWeapon::laser && r.shooter==41 && r.launch_clock==12750;
        });
        if(s.source_clock()!=12854 || shots!=2 || s.actors.at(18).hull!=-1 ||
           s.randomState()!=438247199)
            throw std::runtime_error("Unexpected incoming fighter volley");
        ++s.fields_;
        s.round_impacts_.clear();
        s.advance_rounds(s.world_,12872);
        if(s.impacts().size()!=2 || s.actors.at(18).hull!=-401 || s.randomState()!=438247199)
            throw std::runtime_error("Fighter laser pair missing before traffic wake");
        for(const auto& h:s.impacts())
            if(h.weapon!=FlightWeapon::laser || h.actor_id!=18 || h.expired ||
               h.age_clock!=12863-12750 || h.damage!=200)
                throw std::runtime_error("Fighter laser contact mismatch");
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    for(int i=0;i<618;++i)session.field(0);
    ScenarioProbe::check(session.scenario);
    std::cout<<"Movie 1 matched both fighter laser contacts before the traffic wake\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
