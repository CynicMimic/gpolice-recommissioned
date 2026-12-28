// Feed the private Story 12 HUD rows from retail-road-turnback.py.
#include "session.hpp"
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void turnbacks(Scenario& game) {
        auto tables=*game.steering_tables_;
        const RoadMap::Point position{3246080,100,5584896};
        int count=0;
        int ambient,heading,tile,mode,action,region,direction;
        RoadMap::Point endpoint{};
        while(std::cin>>ambient>>heading>>tile>>mode>>action>>region>>direction
              >>endpoint[0]>>endpoint[1]>>endpoint[2]) {
            if(heading<0 || heading>3 || (tile!=33 && tile!=34) || mode< -1 || mode>2 ||
               ((mode==-1)!=(count==0)))throw std::runtime_error("bad road input");
            auto traffic=game.road_traffic(18,463810);
            traffic.peers.clear();
            traffic.signals=nullptr;
            if(mode>=0) {
                // One straight gate lane for each controlled heading.
                traffic.gates.clear();
                if(mode)traffic.gates.push_back({{position[0],1100,position[2]},
                                                {65536,31480,65536},heading,mode==2,1});
                auto& r=tables.roads.regions.at(3);
                const int x=(position[0]>>14)-r.x0,z=(position[2]>>14)-r.z0;
                r.cells.at(z*r.width+x)={{tile,0,0},{}};
                tables.roads.lanes.at(tile).fill(heading*16+1);
            }
            RoadDriver d;
            d.active=true;d.ambient=ambient;d.heading=heading;d.region=3;
            d.position=d.endpoint=position;d.speed=2000;d.cruise=2500;d.clearance=100;
            if(tables.roads.surface(d.region,d.position).tile!=tile ||
               !d.plan(tables,d.region,{3204298,22000,5605163},-1,RoadOrder::attack,&traffic))
                throw std::runtime_error("missing gate lane");
            if(d.action!=action || d.heading!=direction || d.region!=region ||
               (action!=1 && d.endpoint!=endpoint))
                throw std::runtime_error("gate case "+std::to_string(count)+": wanted action "+
                                         std::to_string(action)+", got "+std::to_string(d.action));
            ++count;
        }
        if(!std::cin.eof() || count!=49)throw std::runtime_error("expected 49 gate rows");
        std::cout<<"Rearguard and 48 controlled PAL gate actions matched\n";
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
    ScenarioProbe::turnbacks(game.scenario);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
