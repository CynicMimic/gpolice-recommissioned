// Movie 3, European PAL. Compare the pilot cut and relative timing of the next volleys.
#include "session.hpp"
#include <array>
#include <iostream>
#include <stdexcept>

namespace {
using namespace woj::mission;
constexpr auto cannon=FlightWeapon::cannon, laser=FlightWeapon::laser;
struct Shot { int launch;FlightWeapon weapon;int x,y,z; };
constexpr std::array shots{
    Shot{59300,cannon,4224330,37238,1543701},
    Shot{59400,cannon,4209413,47988,1556965},
    Shot{59550,cannon,4226561,37772,1545724},
    Shot{59650,cannon,4212260,48044,1557864},
    Shot{59650,cannon,4212274,47686,1557731},
    Shot{59650,laser,4213553,46547,1557643},
    Shot{59650,laser,4213451,49072,1558579},
    Shot{59800,cannon,4229786,38565,1549728},
    Shot{59800,cannon,4230064,38500,1549475},
    Shot{59800,laser,4231769,38649,1549579},
    Shot{59800,laser,4229808,39105,1551370}
};
struct Hit { int at,launch;FlightWeapon weapon;int hull; };
constexpr std::array hits{
    Hit{59807,59650,laser,4000},
    Hit{59814,59650,laser,3800},
    Hit{59927,59800,laser,3600},
    Hit{59934,59800,laser,3400},
    Hit{59962,59650,cannon,3200},
    Hit{59962,59650,cannon,3137},
    Hit{60040,59800,cannon,3074},
    Hit{60040,59800,cannon,3011}
};

int replay(Session& session) {
    const auto& s=session.scenario;
    std::size_t fired=0,seen=0;
    int phase=0;
    while(s.source_clock()<60200 && s.result==MissionResult::flying) {
        const int previous=s.source_clock();
        const int before=previous>=59200?s.actors.at(49).hull:0;
        session.field(0);
        const int now=s.source_clock();
        // The 55000 Move and the outgoing cast share a deadline.
        if(previous<55000 && now>=55000)for(int id:{41,42,43}) {
            const auto& a=s.actors.at(id);
            if(!a.active || !a.steering.visible || a.steering.next_callback!=55050)
                throw std::runtime_error("Lost visible pilot at 55000");
        }
        // The retiring aircraft has no final pilot callback on the cut.
        for(int id:{41,42}) {
            const int due=id==41?57000:58000;
            if(previous<due && now>=due) {
                const auto& a=s.actors.at(id);
                if(a.active || a.steering.next_callback!=due)
                    throw std::runtime_error("Pilot ran through cut at "+std::to_string(due));
            }
        }
        if(previous<59200)continue;
        for(const auto& shot:s.roundLaunches()) {
            if(shot.turret || (shot.weapon!=cannon && shot.weapon!=laser))continue;
            const auto& ref=shots.at(fired++);
            // The original targets and patrol are now on the same clock.
            if(fired==1)phase=shot.clock-ref.launch;
            if(shot.clock!=ref.launch || shot.weapon!=ref.weapon || shot.position.x!=ref.x ||
               shot.position.y!=ref.y || shot.position.z!=ref.z)
                throw std::runtime_error("Unexpected launch near "+std::to_string(shot.clock));
        }
        int hull=before;
        for(const auto& h:s.impacts()) {
            if(h.actor_id!=49 || h.expired)continue;
            const auto& ref=hits.at(seen++);
            if(ref.at<previous || ref.at>now || ref.at-ref.launch!=h.age_clock ||
               ref.weapon!=h.weapon || ref.hull!=hull)
                throw std::runtime_error("Unexpected contact near "+std::to_string(ref.at));
            hull-=h.damage;
        }
        if(s.actors.at(49).hull!=hull)
            throw std::runtime_error("Unexpected hull after fighter fire");
    }
    if(fired!=shots.size() || seen!=hits.size() || s.actors.at(49).hull!=2948)
        throw std::runtime_error("Incomplete fighter exchange");
    return phase;
}
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    const int phase=replay(session);
    std::cout<<"Movie 3 matched both cuts, 11 origins and 8 relative contacts. "
             <<"Native minus PAL launch clock = "<<phase<<'\n';
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
