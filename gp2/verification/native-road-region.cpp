// S11 gate convoy. The expected spawns and trigger slab come from retail-road-region.py.
#include "session.hpp"
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void convoy(Scenario& game) {
        int starts=0,crossings=0;
        for(int id:{32,33,34,35,36,40}) {
            char kind;
            int actor,region,x,y,z;
            if(!(std::cin>>kind>>actor>>region>>x>>y>>z) || kind!='S' || actor!=id || region!=4)
                throw std::runtime_error("expected PAL spawn row");
            auto car=game.actors.at(id);
            car.position=car.spawn;
            game.start_ground(car,0);
            if(!car.ground_spawn_road || !game.begin_road(car,0)
               || car.steering.road.region!=region)continue;
            ++starts;
            auto& road=car.steering.road;
            if(road.position[0]!=x || car.spawn.y!=y || road.position[2]!=z)
                throw std::runtime_error("road cell mismatch");
            auto traffic=game.road_traffic(id,0);
            for(int n=0;n<150;++n) {
                road.advance_clock(road.next_clock);
                const int z=road.position[2];
                if(!road.plan(*game.steering_tables_,road.region,{2440533,2000,4485120},
                              -1,RoadOrder::move,&traffic))break;
                road.next_clock+=road.interval;
                if(road.region==3) {
                    if(z<4587520 || z>4718592)throw std::runtime_error("outside PAL gate");
                    ++crossings;
                    break;
                }
            }
        }
        std::cout<<starts<<" road starts and "<<crossings<<" crossings\n";
        if(starts!=6 || crossings!=6)throw std::runtime_error("S11 road assignment");
        const auto traffic=game.road_traffic(-1,0);
        int count=0;
        char kind;
        while(std::cin>>kind) {
            RoadDriver d{};
            d.region=255;
            int expected;
            if(kind!='G' || !(std::cin>>d.position[0]>>d.position[1]>>d.position[2]>>d.heading>>expected))
                throw std::runtime_error("expected PAL gate row");
            if(traffic.gate_region(d).value_or(d.region)!=expected)
                throw std::runtime_error("gate mismatch on case "+std::to_string(count));
            ++count;
        }
        if(!std::cin.eof() || count!=360)throw std::runtime_error("incomplete gate inputs");
        std::cout<<count<<" PAL gate decisions matched\n";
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
    ScenarioProbe::convoy(game.scenario);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
