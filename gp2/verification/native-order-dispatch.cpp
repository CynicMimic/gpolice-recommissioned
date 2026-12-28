// PAL SCES-01625. See steering-reference/order_dispatch.py for the original callbacks.
#include "session.hpp"
#include "steering_traffic.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;
using steering::Vector;

static void require(bool ok,const char* what) {
    if(!ok)throw std::runtime_error(what);
}

static void flight_orders(const SteeringTables& tables) {
    for(int i=0;i<128;++i) {
        int state=0;
        Vector p{100000+i*12,-200*i,3000},q{9000,30,i*500};
        require(!steering::flee_course(state,p,q) && state==20,"Flee did not wait one callback");
        auto goal=q;
        require(steering::flee_course(state,p,goal),"No escape point");
        for(int k=0;k<3;++k)require(goal[k]==16*(p[k]-q[k]),"Wrong Flee point");
        state=i%5+1;
        require(steering::flee_course(state,p,goal) && goal==Vector{},"Interrupted departure");
    }
    require(!steering::flee_model(126) && steering::flee_model(117)==4063 &&
            steering::flee_model(179)==4260 && steering::flee_model(206)==4260 &&
            steering::flee_model(230)==4212 && steering::flee_model(236)==4203,
            "Flee drawable mapping");
    for(bool reverse:{false,true})for(int heading=0;heading<65536;heading+=16384) {
        steering::Actor tug;
        tug.type=189;
        Vector target{100000,500,100000};
        auto goal=target;
        const auto basis=steering::heading_matrix(tables,heading);
        steering::approach_cargo(tug,tables,goal,basis,reverse);
        const int gap=reverse?-32000:32000;
        for(int k=0;k<3;++k)require(goal[k]==target[k]+gap*basis[6+k]/16384,"Cargo approach end");
        tug.position=goal;
        tug.motion.yaw=std::int16_t(heading+(reverse?32768:0));
        goal=target;
        steering::approach_cargo(tug,tables,goal,basis,reverse);
        require(tug.approach_gap==22000 && (tug.approach_flags&0x10000),"Cargo inner approach");
    }
}

static void road_orders(SteeringTables& tables) {
    RoadMap::Region region;
    region.width=region.height=8;region.cells.resize(64);
    for(auto& cell:region.cells)cell.lower={2,0,0};
    tables.roads.regions={region};
    auto& lane=tables.roads.lanes[2];
    lane.fill(1);
    RoadDriver car;
    require(car.begin(tables.roads,0,{43008,0,43008},0,4000,600,0),"No test road");
    StreetSignals signals;
    RoadTraffic traffic;
    traffic.signals=&signals;
    Vector end{43008,600,90000};
    lane.fill(65);
    signals.acquire(tables.roads,car,car.position,false);
    car.previous_clock=10000;
    require(car.plan(tables,0,end,-1,RoadOrder::move,&traffic) && car.action==17 && car.signal,"Red light fixture");
    require(car.plan(tables,0,end,-1,RoadOrder::fast,&traffic) && car.action==1 &&
            !car.signal && signals.active.empty() && car.velocity[2]>0,"MoveCarFast stalled at red light");
    lane.fill(2);
    car.speed=4000;
    auto slow=car;
    require(slow.plan(tables,0,end,-1) && slow.speed==3000,"Ordinary bend speed");
    require(car.plan(tables,0,end,-1,RoadOrder::fast) && car.speed==4000,"Fast bend speed");
    lane.fill(1);
    car.action=1;car.heading=0;car.speed=4000;
    require(car.plan(tables,0,end,5000,RoadOrder::catch_up) && car.speed==5000,"Escort behind");
    require(car.plan(tables,0,end,9000,RoadOrder::catch_up) && car.speed==5333,"Escort speed cap");
    require(car.plan(tables,0,end,2000,RoadOrder::patrol) && car.speed==2000,"Escort ahead");
}

static void play(const std::filesystem::path& assets,int mission) {
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,false);
    auto& s=game.scenario;
    auto& actors=s.actors;
    if(mission==8) {
        // Stock events 1,7,8,9,10. No player input or state edits.
        int step=0;
        const int markers[]{59,60,61,62,-1};
        for(int field=1;field<=15000;++field) {
            game.field(0);
            const auto& lead=actors.at(8);
            if(step<4 && lead.target==markers[step+1]) {
                ++step;
                std::cout<<"Story 8 field "<<field<<" target "<<lead.target<<"\n";
            }
            for(int id:{8,9,11,12}) {
                const auto& a=actors.at(id);
                require(a.active && a.steering.road.active && !a.steering.road.unhandled,"Convoy left road controller");
                require(a.order==(step==4?0:35) && a.target==markers[step],"Wrong convoy order");
            }
            if(step!=4)continue;
            for(int k=0;k<60;++k)game.field(0);
            for(int id:{8,9,11,12}) {
                const auto& road=actors[id].steering.road;
                require(road.active && !road.speed && road.velocity==Vector{},"Stop kept road velocity");
            }
            return;
        }
        throw std::runtime_error("Convoy did not reach Stop");
    }
    if(mission==23) {
        bool accelerated=false,slowed=false;
        for(int field=0;field<1200;++field) {
            game.field(0);
            for(int id:{35,36}) {
                const auto& a=actors.at(id);
                const auto& road=a.steering.road;
                require(a.order==3 && a.target==34 && road.active,"Escort did not follow on road");
                accelerated|=road.speed>road.cruise;
                slowed|=road.speed<road.cruise;
            }
        }
        require(accelerated && slowed,"Escort did not adapt speed");
        return;
    }
    // Isolate real orders without requiring a campaign failure or a full flight.
    const int actor=mission==3?14:9;
    auto& a=actors.at(actor);
    require(a.active,"Missing test aircraft");
    a.order=mission==3?8:35;a.target=mission==3?s.player_id:7;++a.order_generation;
    for(int field=0;field<80;++field) {
        game.field(0);
        const auto& c=a.steering;
        if(!c.active || c.command!=a.order || c.chosen!=a.target)continue;
        if(mission==3 && c.state==20)return;
        if(mission==20 && c.approach_gap==32000)return;
    }
    throw std::runtime_error("Missing aircraft callback");
}

int main(int argc,char** argv) try {
    if(argc!=5) {
        std::cerr<<"usage: woj-order-dispatch-check STORY_03 STORY_08 STORY_20 STORY_23\n";
        return 2;
    }
    require(SDL_Init(SDL_INIT_AUDIO)==0,"Audio unavailable");
    auto tables=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");
    flight_orders(tables);
    road_orders(tables);
    int i=1;
    for(int mission:{3,8,20,23})play(argv[i++],mission);
    std::cout<<"PASS aircraft, cargo, signals, bend speeds, convoy stop and escort\n";
} catch(const std::exception& ex) {
    std::cerr<<ex.what()<<'\n';
    return 1;
}
