#include "../raptor_avoidance.hpp"
#include <iostream>
int main(int argc,char**argv) {
    if(argc<2 || argc>3)return 2;auto t=woj::mission::load_steering_tables(argv[1]);
    using namespace woj::mission;using namespace woj::mission::steering;
    Vector p,v;Matrix frame;int peak,count,hasgate,heading,desired;
    while(std::cin>>p[0]) {
        std::cin>>p[1]>>p[2];for(int& n:v)std::cin>>n;std::cin>>peak;for(auto& n:frame)std::cin>>n;std::cin>>heading>>desired>>count;
        std::vector<CollisionVolume> volumes(count);std::vector<const CollisionVolume*> refs;
        for(auto& volume:volumes){std::cin>>volume.shape;for(auto& n:volume.center)std::cin>>n;for(auto& n:volume.half)std::cin>>n;if(argc==3)for(auto& n:volume.half)n*=256;refs.push_back(&volume);}
        GroundGate gate;std::cin>>hasgate;for(auto& n:gate.center)std::cin>>n;for(auto& n:gate.half)std::cin>>n;
        auto a=raptor_paths(t,p,v,peak,frame);a.heading=heading;
        if((unsigned(peak)>>3)!=0)raptor_costs(a,refs,hasgate?std::optional<GroundGate>(gate):std::nullopt,desired);
        // Original bounds are emitted only if the predictor reaches its query.
        std::cout<<a.mask<<' '<<a.obstacle_height<<' '<<a.heading<<' '<<a.jump_type;
        for(int n:a.lo)std::cout<<' '<<n;for(int n:a.hi)std::cout<<' '<<n;
        for(auto n:a.costs)std::cout<<' '<<n;for(bool n:a.gate)std::cout<<' '<<n;
        for(const auto& path:a.paths)for(const auto& point:path)for(int n:point)std::cout<<' '<<n;
        std::cout<<'\n';
    }
}
