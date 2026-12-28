// Test the camera independently of the flight controller. Optional arguments
// name imported PAL mission folders, never a live game or player profile.
#include "gate_view.hpp"
#include <cstdlib>
#include <iostream>

using namespace woj::mission;
namespace {
void check(bool ok,const char* why) {
    if(!ok){std::cerr<<"Gate view failed: "<<why<<'\n';std::exit(1);}
}

void passage(const std::vector<WorldRegion>& regions,const std::vector<CollisionGate>& gates,
             const CollisionGate& gate,const std::vector<ViewRange>& domes) {
    const auto a=std::size_t(gate.source),b=std::size_t(gate.destination);
    const auto& box=regions[a].play_bounds;
    const bool x=gate.yaw&16384;
    const int sign=(gate.yaw&32768)?-1:1;
    const auto wall=sign>0?box.max:box.min;
    constexpr double pi=3.14159265358979323846;
    auto view=[&](std::size_t region,double distance,double turn=0,double offset=0) {
        const double along=(x?wall.x:wall.z)+sign*distance;
        const double across=gate.position[x?2:0]+offset;
        const Vec3 eye{x?along:across,gate.position[1]+10240.,x?across:along};
        return gate_view(regions,gates,region,{},domes,eye,gate.yaw*pi/32768+turn,0);
    };
    // In Mission 11 the first probe is exactly at the start of the
    // perpendicular gate's approach. Check what would actually be drawn.
    for(const auto& v:{view(a,-49153),view(a,0,0,32769)})
        check(v.region==a && v.depth==domes[a] && v.air==1 && v.lighting==0,"outside throat");
    check(view(a,-1).region==a && view(a,1).region==b,"open entrance");
    check(view(a,1).depth.black<262144 && view(a,1).air<1e-6,"neutral entrance");
    check(view(b,262143).depth==domes[b] && view(b,262143).air==1,"full exit range");
    for(double d:{1.,32768.,114688.,131072.,150000.,244000.,262143.}) {
        check(view(a,d).region==b && view(b,d,pi).region==a,"both directions");
        for(int k=0;k<=180;++k) {
            const auto left=view(a,d,k*pi/180),right=view(b,d,k*pi/180);
            check(left.region==right.region && left.depth==right.depth &&
                  std::abs(left.air-right.air)<1e-10 && left.lighting==right.lighting,
                  "same pose from either simulation region");
            check(left.depth.fade<left.depth.black && left.depth.black<left.depth.far_plane &&
                  left.air>=0 && left.air<=1,"valid profile during turn");
        }
    }
}
}

int main(int argc,char** argv) {
    std::vector<WorldRegion> r(2);
    r[0].play_bounds={{-65536,0,-500000},{65536,196608,0}};
    r[1].play_bounds={{-65536,0,262144},{65536,65536,393216}};
    const std::vector<ViewRange> domes{furthest_range(1310720,1310720),furthest_range(393216,393216)};
    std::vector<CollisionGate> gates{{0,1,0,{0,10240,-49152},0,196608,0,0,1,true},
                                     {1,0,0,{0,10240,294912},32768,65536,0,32768,1,true}};
    passage(r,gates,gates[0],domes);
    passage(r,gates,gates[1],domes);
    auto test=[&](ViewRange range) {return gate_view(r,gates,0,range,{},Vec3{0,20480,131072},0,0);};
    check(!test({}).door,"Original unchanged");
    check(test(view_range(156107)).region==1,"Further");
    auto unlocked=view_range(8388608);unlocked.unlocked=true;
    check(test(unlocked).region==1 && test(unlocked).depth.unlocked,"Unlocked");
    gates[1].open=false;check(!test(unlocked).door,"reverse closed");
    gates[1].open=true;gates[0].open=false;check(!test(unlocked).door,"closed");
    gates[0].open=true;gates[1].position[0]=1;check(!test(unlocked).door,"misaligned");
    gates[1].position[0]=0;gates[0].destination=4;check(!test(unlocked).door,"bad link");
    gates[0].destination=0;check(!test(unlocked).door,"self link");

    for(int i=1;i<argc;++i) {
        const std::filesystem::path dir=argv[i];
        const auto world=load_world(dir/"world.bin");
        const auto collision=load_collision(dir/"collision.bin");
        std::vector<ViewRange> ranges;
        for(const auto& region:world.regions) {
            const auto& d=region.domain;
            ranges.push_back(furthest_range(d.max.x-d.min.x,d.max.z-d.min.z));
        }
        collision.set_gates(-1,-1,true); // local fixture, all doors open
        unsigned spans=0;
        for(const auto& g:collision.gates) {
            passage(world.regions,collision.gates,g,ranges);
            const GateLighting match(world.regions,g);
            spans+=match.spans.size();
        }
        std::cout<<dir.filename()<<" "<<collision.gates.size()<<" directions, "<<spans<<" matching light groups\n";
    }
    std::cout<<"Gate view checks passed\n";
}
