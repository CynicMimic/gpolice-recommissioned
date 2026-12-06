// Optional route authoring tool. Only Session::field() changes the game state.
#include "flight_geometry.hpp"
#include "session.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>

using namespace woj::mission;
using namespace woj::mission::flight_math;

namespace {
enum class Task { move, fight, scan };
struct Assignment { int target; Task task = Task::move; };

bool fired(const Scenario& scenario, int event) {
    return std::find(scenario.fired.begin(),scenario.fired.end(),event) != scenario.fired.end();
}

Assignment first_hostile(const Scenario& scenario, std::initializer_list<int> group) {
    for (int actor : group)
        if (scenario.actors.at(actor).active) return {actor,Task::fight};
    return {-1};
}

Assignment rescue(const Session& game, const WorldData& world) {
    // Intercept attackers with a clear shot and give priority to those
    // closing on Epsilon 2, the police APC in the final distress call.
    const auto& escort=game.scenario.actors.at(53);
    double best=1e18;
    Assignment assignment{-1};
    for (int id=54; id<=61; ++id) {
        const auto& bike=game.scenario.actors.at(id);
        if (!bike.active) continue;
        // Two bikes approach Epsilon 2 from the opposite entrance, well ahead of the main pack.
        if ((game.scenario.actors[54].active || game.scenario.actors[58].active) && id!=54 && id!=58) continue;
        const auto delta=sub(bike.position,game.flight.position);
        const double range=length(delta);
        double cost=range;
        for (const auto& box : world.regions.at(game.panel.world_region).solids) {
            if (box_crossing(game.flight.position,delta,box).fraction<1-4000/range) {
                cost+=600000;
                break;
            }
        }
        cost+=length(sub(bike.position,escort.position))*10;
        if (cost<best) { best=cost; assignment={id,Task::fight}; }
    }
    return assignment;
}

Assignment assignment(const Session& game, const WorldData& world, bool defend_transport) {
    const auto& scenario=game.scenario;
    // Authored proximity events and the waypoint on the approach to each.
    constexpr std::array<std::pair<int,int>,7> patrol{{
        {4,86}, {17,73}, {19,88}, {20,79}, {23,87}, {24,75}, {27,77}
    }};
    for (const auto& [event,waypoint] : patrol)
        if (!fired(scenario,event)) return {waypoint};

    if (!fired(scenario,31)) return first_hostile(scenario,{20,21,22,23});
    if (!fired(scenario,33)) return {scenario.actors.at(25).active ? 25 : 26};
    if (!fired(scenario,38)) return first_hostile(scenario,{27,29,30,31,28});
    if (!fired(scenario,42)) return {82};
    if (!fired(scenario,48)) return {90};
    if (!fired(scenario,49)) return {89};
    for (int i=0; i<3; ++i)
        if (!fired(scenario,53+i)) return {45+i,Task::scan};
    if (!fired(scenario,63)) {
        if (scenario.actors.at(50).active) return {50,Task::fight};
        return {47};
    }
    if (!fired(scenario,64)) return first_hostile(scenario,{51,52});
    if (defend_transport && fired(scenario,65) && !fired(scenario,67) && !fired(scenario,69))
        return rescue(game,world);
    return {82};
}

unsigned pilot(const Session& game, const WorldData& world, unsigned previous, bool defend_transport) {
    if (game.panel.screen==Screen::training) return (previous & 1) ? 0 : 1;
    const auto [id,task]=assignment(game,world,defend_transport);
    if (id<0) return 0;
    const auto& actor=game.scenario.actors.at(id);
    const auto& ship=game.flight;
    Vec3 dest=actor.position;
    if (id==82) {
        // The authored volume includes the roof. Aim for its exposed surface.
        for (const auto& b : world.regions.at(game.panel.world_region).solids)
            if (dest.x>b.min.x && dest.x<b.max.x && dest.z>b.min.z && dest.z<b.max.z &&
                dest.y>=b.min.y && dest.y<b.max.y+2000)
                dest.y=b.max.y+2000;
    }
    Vec3 delta=sub(dest,ship.position);
    double distance=length(delta);
    const double horizontal=std::hypot(delta.x,delta.z);
    bool blocked=false;
    if (distance>1000) {
        for (const auto& box : world.regions.at(game.panel.world_region).solids) {
            const auto hit=box_crossing(ship.position,delta,box,{700,320,700});
            if (hit.fraction<.85 && hit.fraction<1-5000/distance) { blocked=true; break; }
        }
    }
    const bool avoid=blocked && (task!=Task::move || distance>17000);
    if (avoid) dest.y=std::max(dest.y,ship.position.y+50000);
    else if (task==Task::fight) dest=add(dest,scale(actor.velocity,distance/(75000*4.0625)));

    delta=sub(dest,ship.position);
    distance=length(delta);
    const double yaw=std::remainder(std::atan2(delta.x,delta.z)-ship.yaw,turn);
    const double pitch=std::atan2(delta.y,std::hypot(delta.x,delta.z))-ship.pitch;
    const auto relative=sub(actor.velocity,ship.velocity);
    const double bearing_speed=(relative.x*delta.z-relative.z*delta.x) /
                               std::max(1.,delta.x*delta.x+delta.z*delta.z);
    const double steer=yaw-ship.roll*.63+std::clamp(bearing_speed,-5.,5.)*.15;

    unsigned mask=0;
    if (steer>.018) mask|=1<<7;
    if (steer<-.018) mask|=1<<6;
    if (pitch>.01) mask|=1<<5;
    if (pitch<-.01) mask|=1<<4;
    // Keep the existing combat ranges; cargo scans need a shorter approach.
    // Urban target visibility rejects targets beyond 111793 units on either
    // horizontal axis. The old 145000-unit scan stop could hold forever with
    // an acquired but invisible cargo target. Approach well inside the limit.
    const double hold_range=task==Task::scan ? 70000 :
                            (id>=54 && id<=61) ? 180000 : 145000;
    const bool hold_position=task!=Task::move && !avoid && distance<hold_range;
    if (!hold_position && std::abs(yaw)<.65 && std::abs(pitch)<.55 && distance>2500) mask|=1;
    if (avoid && horizontal>5000) mask|=1<<10;
    if (task==Task::fight && !avoid && std::abs(yaw)<.12 && std::abs(pitch)<.12) {
        if (!defend_transport || ship.cannon_charge>0) mask|=1<<1;
        if (ship.aimed_actor==id && distance>15000) mask|=1<<8;
    }
    return mask;
}
}

int main(int argc, char** argv) {
    const bool defend_transport=argc==4 && std::string(argv[3])=="--rescue";
    if (argc!=3 && !defend_transport) {
        std::cerr<<"Usage: native-patrol-pilot ASSET_DIRECTORY OUTPUT.pad [--rescue]\n";
        return 2;
    }
    const std::filesystem::path assets=argv[1];
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if (SDL_Init(SDL_INIT_AUDIO)!=0) throw std::runtime_error(SDL_GetError());
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,false);
    std::ofstream route(argv[2]);
    route.exceptions(std::ios::badbit|std::ios::failbit);
    route<<"# Back on Patrol | controller-only native PAL Mission 1 qualification.\n\n";

    std::vector<std::pair<int,const char*>> milestones{
        {2,"deployment"}, {27,"patrol"}, {31,"first-ambush-clear"},
        {39,"escort-secured"}, {42,"rearmed"}, {55,"three-scans"},
        {63,"dropped-target"}, {64,"final-ambush-clear"}
    };
    if (defend_transport) milestones.emplace_back(67,"epsilon-two-rescued");
    milestones.emplace_back(66,"mission-accomplished");
    std::size_t stage=0;
    unsigned last=0, count=0;
    auto flush=[&] {
        if (count) route<<"run "<<count<<" "<<std::hex<<last<<std::dec<<"\n";
        count=0;
    };
    while (game.fields<60000 && game.panel.screen!=Screen::result) {
        const unsigned mask=pilot(game,world,last,defend_transport);
        if (mask!=last) flush();
        last=mask;
        ++count;
        game.field(mask);
        while (stage<milestones.size() && fired(game.scenario,milestones[stage].first)) {
            flush();
            route<<"snap "<<milestones[stage].second<<"\n";
            std::cerr<<milestones[stage].second<<" ";game.report(std::cerr);
            ++stage;
        }
    }
    flush();
    game.report(std::cout);
    return game.scenario.result==MissionResult::success && stage==milestones.size() ? 0 : 1;
}
