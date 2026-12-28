// European Story 2, neutral staged entry. See docs/TRAFFIC-FLIGHT-AUDIT.md.
#include "session.hpp"
#include "dome_route.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

namespace woj::mission {
struct ScenarioProbe {
    static steering::Vector camera_at(const Scenario& game,int clock) {
        auto motion=game.camera_motion.at(game.viewpoint);
        if(!motion.initialized || clock<motion.last || clock>=motion.next)
            throw std::runtime_error("Camera sample outside current motion step");
        steering::advance_position(motion.position,motion.fraction,motion.velocity,clock-motion.last);
        return motion.position;
    }
};
}

namespace {
void check_lane(const SteeringTables& tables) {
    // Same road, destination and nearby car. Only the blocked ground
    // driver abandons the lane change in the four PAL calls.
    for(bool flying:{false,true})for(bool blocked:{false,true}) {
        RoadDriver d{};
        d.active=d.ambient=true;
        d.flying=flying;
        d.position={6563839,35180,2795520};
        d.clearance=d.position[1];
        d.heading=1;
        d.yaw=16384;
        d.speed=d.cruise=6000;
        d.velocity={6026,0,0};
        d.previous_clock=8647;
        d.interval=174;
        RoadTraffic traffic;
        traffic.self=17;
        const RoadMap::Point other{6583872,34713,2791424};
        if(blocked)traffic.peers.push_back({15,6000,-1,other,{6026,0,0},other,{16384,0,0},8647});
        const bool change=flying || !blocked;
        if(!d.plan(tables,0,{802816,0,688128},-1,RoadOrder::move,&traffic) ||
           d.action!=(change?9:1) || d.interval!=(change?97:174) ||
           d.velocity!=(change?steering::Vector{5407,0,-2702}:steering::Vector{6027,0,0}))
            throw std::runtime_error(std::string(flying?"Flying":"Ground")+" lane change"+
                                     (blocked?" with peer":" without peer"));
    }
}

void check_geometry(const SteeringTables& tables) {
    check_lane(tables);
    // Adjacent padded road grids. At the common edge the first grid wins.
    RoadMap roads;
    roads.regions={{0,0,32,32,{}},{16,0,32,32,{}}};
    for(const auto& [x,z,expected]:std::array<std::array<int,3>,6>{{
        {24*16384,12*16384,0},{24*16384+1,12*16384,1},
        {40*16384,8*16384,1},{40*16384+1,8*16384,0},
        {32*16384,8*16384-1,0},{32*16384,24*16384,1}
    }})if(roads.camera_region({x,0,z})!=expected)
        throw std::runtime_error("Camera road boundary");
    CollisionData city;
    city.regions.resize(1);
    CollisionVolume wall{};
    wall.half={100000,100000,100000};
    city.regions[0].push_back(wall);
    for(int heading : {0,16384,32768,49152}) {
        CollisionGate gate{};
        gate.width=1;
        gate.yaw=heading;
        // Put the corridor centre on the pilot. Even the first sample is
        // inside. The unselected gate must not hide the blocking wall.
        gate.position=dome_corridor(gate);
        for(auto& component:gate.position)component=-component;
        for(int family : {1,3}) {
            steering::Motion m{};
            m.family=family;
            m.velocity={0,0,8000};
            m.pitch_rate=900;
            m.yaw_rate=1200;
            m.bank_rate=525;
            m.period=1;
            const auto frame=steering::heading_matrix(tables,0);
            if(steering::avoidance(tables,m,frame,{},city,0)!=1055)
                throw std::runtime_error("Unselected gate changed wall avoidance");
            m.probe_countdown=0;
            steering::Avoidance audit;
            const int mask=steering::avoidance(tables,m,frame,{},city,0,&audit,&gate);
            if(mask!=(family==3?32:48) || audit.costs!=std::array<unsigned,5>{})
                throw std::runtime_error("Gate entry should stop scoring before the first sample");
        }
    }
}

struct Decision {
    int deadline, pilot, flags;
    steering::Vector velocity;
};
constexpr Decision decisions[]={
    {4450,8, 50,{ -24,-185,-8717}},
    {4700,8,272,{-227, 232,-8652}},
    {4800,7, 48,{ 326,-153,-8529}},
    {5050,7,144,{ 287,-310,-8924}},
    {7000,7,128,{-257,1064,-8515}},
    {7000,8,128,{ 383, 945,-8941}}
};

void check_opening(Session& session) {
    auto& game=session.scenario;
    std::size_t checked=0;
    bool traffic=false,cut=false;
    for(int field=1;field<=430;++field) {
        session.field(0);
        if(game.source_clock()==4576) {
            if(game.civilians.population!=std::array<int,2>{1,1} || game.randomState()!=652292157u)
                throw std::runtime_error("Camera dome traffic or random state at 4576");
            traffic=true;
        }
        while(checked<std::size(decisions)) {
            const auto& d=decisions[checked];
            const auto& pilot=game.actors.at(d.pilot).steering;
            if(pilot.next_callback<=d.deadline)break;
            if(!pilot.active || pilot.next_callback!=d.deadline+50 ||
               pilot.motion.obstacles!=d.flags || pilot.motion.velocity!=d.velocity)
                throw std::runtime_error("Pilot "+std::to_string(d.pilot)+" at "+std::to_string(d.deadline));
            ++checked;
        }
        if(!cut && game.source_clock()>=7050) {
            if(ScenarioProbe::camera_at(game,7022)!=steering::Vector{6504452,24032,2802561})
                throw std::runtime_error("Incoming camera at the PAL publication clock");
            // Two flying drivers straddle publication of the new camera.
            // Keep the first on its lane and recycle only the second.
            const auto& kept=game.civilians.slots.at(18);
            const auto& moved=game.civilians.slots.at(16);
            if(!kept.road.active || kept.wake!=7189 || kept.road.region!=0 ||
               kept.road.velocity!=steering::Vector{0,0,6026} ||
               !moved.road.active || moved.wake!=7199 || moved.road.region!=0 ||
               moved.road.velocity!=steering::Vector{-6026,0,0} ||
               game.randomState()!=3970843881u)
                throw std::runtime_error("Civilians across the camera cut");
            for(int id:{7,8}) {
                const auto& plane=game.actors.at(id).steering;
                if(plane.next_callback!=7300 || plane.motion.velocity!=(id==7?
                   steering::Vector{-221,1062,-8524}:steering::Vector{380,930,-8891}))
                    throw std::runtime_error("Pilot after camera cut");
            }
            if(!traffic || checked!=std::size(decisions))throw std::runtime_error("Incomplete opening");
            cut=true;
        }
        if(game.source_clock()>=8647) {
            const auto& car=game.civilians.slots.at(17);
            if(!cut || !car.road.active || !car.flying || car.wake!=8744 ||
               car.road.action!=9 || car.road.velocity!=steering::Vector{5407,0,-2702} ||
               car.road.endpoint!=steering::Vector{6572032,35180,2791424})
                throw std::runtime_error("Flying driver at 8647");
            return;
        }
    }
    throw std::runtime_error("Did not reach the lane change");
}
}

int main(int argc,char** argv) try {
    if(argc==3 && std::string(argv[1])=="--regions") {
        const auto roads=RoadMap::load(argv[2]);
        if(roads.regions.empty())throw std::runtime_error("Missing road map");
        int x,z;
        while(std::cin>>x>>z)std::cout<<roads.camera_region({x,0,z})<<'\n';
        return std::cin.eof()?0:2;
    }
    if(argc!=2) {std::cerr<<"Usage: woj-gate-approach-check STORY-02-ASSETS | --regions ROAD-MAP\n";return 2;}
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    const std::filesystem::path dir=argv[1];
    check_geometry(load_steering_tables(dir/"steering.bin"));
    auto world=load_world(dir/"world.bin");
    MissionAudio audio(dir/"audio");
    Session session(world,dir,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
    session.set_civilian_collisions(false);
    check_opening(session);
    session.restart();
    check_opening(session);
    std::cout<<"PASS four lane cases, road edges, four gate headings, fighter and transport, Story 2 traffic through 8647 and eight pilot decisions twice\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
