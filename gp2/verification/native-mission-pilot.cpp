// Feed ordinary digital controls into the same Session used by the standalone game.
#include "flight_geometry.hpp"
#include "session.hpp"

#include <cmath>
#include <fstream>
#include <iostream>

using namespace woj::mission;

namespace {
unsigned controls(const Session& game,unsigned previous) {
    if(game.panel.screen==Screen::training) return (previous&1) ? 0 : 1;
    const auto& scenario=game.scenario;
    const auto& flight=game.flight;
    const int target=scenario.waypointActor();
    if(target<0) return 0;
    const auto delta=flight_math::sub(scenario.actors.at(target).position,flight.position);
    const double yaw=std::remainder(std::atan2(delta.x,delta.z)-flight.yaw,2*std::acos(-1.));
    const double pitch=std::atan2(delta.y,std::hypot(delta.x,delta.z))-flight.pitch;
    const double turn=yaw-flight.roll*.63;
    unsigned pad=0;
    if(turn>.018) pad|=128;
    if(turn<-.018) pad|=64;
    if(pitch>.010) pad|=32;
    if(pitch<-.010) pad|=16;
    if(flight.inventory.vehicle==PlayerVehicle::rhino ||
       (std::abs(yaw)<.65 && std::abs(pitch)<.65 && flight_math::length(delta)>2300)) pad|=1;
    const int aim=flight.aimed_actor;
    if(aim>=0 && std::size_t(aim)<scenario.actors.size() && scenario.actors[aim].hostile) {
        pad|=256;
        if(flight.cannon_charge>0) pad|=2;
    }
    return pad;
}
}

int main(int argc,char** argv) try {
    if(argc!=4) throw std::runtime_error("Expected asset directory, output pad and signed field limit");
    if(SDL_Init(SDL_INIT_AUDIO)!=0) throw std::runtime_error(SDL_GetError());
    const std::filesystem::path dir=argv[1];
    const int limit=std::stoi(argv[3]);
    if(limit<1) throw std::runtime_error("Expected positive field limit");
    const auto world=load_world(dir/"world.bin");
    MissionAudio audio(dir/"audio");
    Session game(world,dir,audio,true);
    std::ofstream out(argv[2]);
    if(!out) throw std::runtime_error("Cannot save controller input");
    unsigned last=0,count=0;
    auto flush=[&] {
        if(count) out<<"run "<<count<<" "<<std::hex<<last<<std::dec<<"\n";
        count=0;
    };
    for(int n=0;n<limit && game.panel.screen!=Screen::result;++n) {
        const unsigned pad=game.panel.screen==Screen::briefing ? 1 : controls(game,last);
        if(pad!=last) flush();
        last=pad;
        ++count;
        game.field(pad);
    }
    flush();
    out<<"snap finish\n";
    game.report(std::cout);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 1;
}
