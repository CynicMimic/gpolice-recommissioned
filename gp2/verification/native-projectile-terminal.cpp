#include "flight_geometry.hpp"
#include "scenario.hpp"
#include <iostream>
#include <limits>

using namespace woj::mission;
using namespace woj::mission::flight_math;

namespace woj::mission {
struct ScenarioProbe {
    static bool caller(FlightWeapon weapon,int ticks,int lifetime,int offset,bool expect_wall) {
        CollisionData data;
        data.regions.resize(1);
        CollisionVolume wall{};
        wall.half={800,800,800};
        const int half=weapon==FlightWeapon::laser?100:300;
        wall.center[2]=800+half+ticks*156+offset;
        data.regions[0]={wall};
        FlightWorld world;
        world.retail=&data;
        Scenario s;
        s.fields_=1;
        Scenario::Round shot{{},{0,0,1040*156},lifetime/1040.,-1};
        shot.collision_class=1;
        shot.weapon=weapon;
        shot.wall_half=half;
        shot.launch_clock=0;
        s.rounds_.push_back(shot);
        s.advance_rounds(&world);
        if(expect_wall)return s.rounds().empty() && s.impacts().size()==1 &&
            !s.impacts()[0].expired && s.impacts()[0].age_clock==ticks && s.impacts()[0].normal.z==-1;
        if(lifetime==ticks)return s.rounds().empty() && s.impacts().size()==1 && s.impacts()[0].expired;
        return s.rounds().size()==1 && s.impacts().empty();
    }
};
}

namespace {
bool callers() {
    if(!ScenarioProbe::caller(FlightWeapon::cannon,20,1000,78,true) ||
       !ScenarioProbe::caller(FlightWeapon::cannon,20,1000,156,false) ||
       !ScenarioProbe::caller(FlightWeapon::cannon,20,20,78,false) ||
       !ScenarioProbe::caller(FlightWeapon::laser,20,700,78,true) ||
       !ScenarioProbe::caller(FlightWeapon::laser,20,700,156,false) ||
       !ScenarioProbe::caller(FlightWeapon::laser,20,20,78,false))return false;
    // The player still steps by 20.8 clocks and queries 21. Keep its
    // existing short ray here until that other timeline is measured.
    CollisionData data;
    data.regions.resize(1);
    CollisionVolume wall{};
    wall.half={800,800,800};
    wall.center[2]=800+300+21*156+78;
    data.regions[0]={wall};
    FlightWorld world;
    world.retail=&data;
    world.gyro_mode=FlightWorld::GyroMode::tracking;
    Flight flight;
    flight.projectiles.push_back({FlightWeapon::cannon,{},{0,0,1040*156},1000/1040.,-1});
    flight.step(.02,{},world);
    return flight.projectiles.size()==1 && flight.impacts.empty();
}

bool boundaries() {
    CollisionData data;
    data.regions.resize(1);
    FlightWorld world;
    world.retail=&data;
    world.region=0;
    int checked=0,missed=0,early=0,bad=0,short_only=0;
    for(int axis=0;axis<3;++axis)for(int sign:{-1,1})for(bool flat:{false,true})
    for(int half:{100,300})for(int ticks:{1,2,8,20,100})
    for(int speed:{40,156,320})for(int offset:{-1,0,1,speed/2,speed-1,speed,speed+1}) {
        CollisionVolume wall{};
        wall.half={800,800,800};
        wall.center[axis]=sign*(800+half+ticks*speed+offset);
        if(flat) {
            CollisionPlane plane{};
            plane.normal[axis]=-sign*16384;
            plane.distance=800*256;
            data.planes={plane};
            wall.plane_count=1;
        }
        data.regions[0]={wall};
        CollisionVector rate{};
        rate[axis]=sign*speed;
        Vec3 normal{};
        const auto velocity=world_vec(rate,1040.);
        const auto frac=retail_projectile_world(world,{},velocity,ticks,half,&normal,0,true);
        const auto last=retail_projectile_world(world,{},velocity,ticks,half);
        const int expected=(ticks*speed+offset)/speed;
        if(expected>ticks)early+=frac!=miss;
        else if(frac==miss)++missed;
        else if(frac!=double(expected)/ticks || fixed(normal)[axis]!=-sign)++bad;
        if(last==miss && frac!=miss)++short_only;
        if((last==miss)!=(offset>=0))++bad;
        ++checked;
    }
    for(int ticks:{-1,0,CollisionHit::miss,std::numeric_limits<int>::max()})
        for(bool continues:{false,true}) {
            Vec3 normal{1,2,3};
            if(retail_projectile_world(world,{},{},ticks,300,&normal,0,continues)!=miss ||
               normal.x || normal.y || normal.z)++bad;
        }
    std::cout<<checked<<" cases, "<<short_only<<" terminal contacts, "<<missed<<" missed, "
             <<early<<" early, "<<bad<<" invalid\n";
    return !missed && !early && !bad && short_only==1440;
}
}

int main(int argc,char** argv) try {
    if(argc==1)return boundaries() && callers()?0:1;
    if(argc!=2)return 2;
    const auto data=load_collision(argv[1]);
    FlightWorld world;
    world.retail=&data;
    int region;
    unsigned rows=0;
    while(std::cin>>region) {
        CollisionVector at{},speed{},expected_normal{};
        int ticks,half,continuing,expected;
        for(int& n:at)std::cin>>n;
        for(int& n:speed)std::cin>>n;
        std::cin>>ticks>>half>>continuing>>expected;
        for(int& n:expected_normal)std::cin>>n;
        if(!std::cin || ticks<=0 || ticks>=CollisionHit::miss || half<0 || half>65535 ||
           (continuing!=0 && continuing!=1))return 2;
        Vec3 normal{};
        const auto frac=retail_projectile_world(world,world_vec(at,1./256),
            world_vec(speed,1040./256),ticks,half,&normal,region,continuing!=0);
        const int tick=frac==miss?CollisionHit::miss:int(std::lround(frac*ticks));
        ++rows;
        if(tick!=expected || fixed(normal,16384)!=expected_normal) {
            std::cerr<<"Mismatch on row "<<rows<<" at "<<tick<<", expected "<<expected<<"\n";
            return 1;
        }
    }
    std::cout<<rows<<" PAL projectile rows matched\n";
    return rows && std::cin.eof()?0:2;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<"\n";
    return 2;
}
