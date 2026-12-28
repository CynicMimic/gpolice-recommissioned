// Feed the PAL Story 17 HUD decisions from retail-road-exit.py.
#include "session.hpp"
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void pursuit(Scenario& game) {
        steering::Vector from,target,expected;
        int remote,count=0;
        while(std::cin>>from[0]>>from[1]>>from[2]>>target[0]>>target[1]>>target[2]
              >>expected[0]>>expected[1]>>expected[2]>>remote) {
            if(game.roadDestination(*game.world_,from,target,true)!=bool(remote) || target!=expected)
                throw std::runtime_error("pursuit at "+std::to_string(from[0]));
            ++count;
        }
        if(!std::cin.eof() || count!=8)throw std::runtime_error("incomplete pursuit");
        std::cout<<count<<" PAL pursuit destinations matched\n";
    }
    static void exits(Scenario& game) {
        const auto& world=*game.world_;
        const auto& map=game.steering_tables_->roads;
        const auto& goal=game.actors.at(68);
        const auto waypoint=steering::Vector{int(goal.position.x),int(goal.position.y),int(goal.position.z)};
        int x,region,flying,here,desired,tile,desc,after,action,command;
        steering::Vector next;
        int total=0,removed=0;
        while(std::cin>>x>>region>>flying>>here>>next[0]>>next[1]>>next[2]>>desired>>tile>>desc
              >>after>>action>>command) {
            auto car=game.actors.at(5);
            car.active=true;car.destroyed=false;car.order=35;car.target=68;
            car.position={double(x),1097,7292928};
            auto& road=car.steering.road;
            road={};
            road.active=true;road.position={x,1097,7292928};road.flying=flying;
            road.region=region;road.heading=3;road.cruise=road.speed=2300;
            road.next_clock=road.previous_clock=int(std::lround(game.clock*1040));
            const int source=map.camera_region(road.position);
            auto aim=waypoint;
            game.roadDestination(world,road.position,aim,true);
            const auto lane=map.course(region,road.position,desired,3);
            if(here!=source || next!=aim || RoadMap::target_direction(aim,road.position)!=desired ||
               lane.surface.tile!=tile || lane.descriptor!=desc)
                throw std::runtime_error("lane or waypoint at "+std::to_string(x));
            if(!game.steer_road(car,goal,world) || road.region!=after || road.action!=action ||
               car.destroyed!=(command==1) || car.active==car.destroyed || road.unhandled ||
               road.active!=car.active || (car.destroyed && car.hull!=0))
                throw std::runtime_error("road exit at "+std::to_string(x)+" in "+std::to_string(region));
            removed+=car.destroyed;
            ++total;
        }
        if(!std::cin.eof() || total!=214 || removed!=1)throw std::runtime_error("incomplete road exits");
        std::cout<<total<<" PAL road decisions, "<<removed<<" removal\n";
    }
};
}
int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2 && (argc!=3 || std::string_view(argv[2])!="--pursuit"))return 2;
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    const std::filesystem::path assets(argv[1]);
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    game.field(1);
    if(argc==3)ScenarioProbe::pursuit(game.scenario);
    else ScenarioProbe::exits(game.scenario);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
