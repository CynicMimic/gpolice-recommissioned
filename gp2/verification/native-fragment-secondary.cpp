#include "destruction_effects.hpp"
#include <iostream>
using namespace woj::mission;
int main(){unsigned seed;while(std::cin>>seed){Vec3 p;steering::Vector v;std::cin>>p.x>>p.y>>p.z;for(auto& n:v)std::cin>>n;
std::vector<MeshEffect> effects;destruction_sheets(effects,p,v,1000);fragment_secondary_effects(effects,p,v,1000,seed);std::cout<<seed;
for(auto&e:effects){std::cout<<' '<<int(e.origin.x)<<' '<<int(e.origin.y)<<' '<<int(e.origin.z);for(auto n:e.velocity)std::cout<<' '<<n;
std::cout<<' '<<e.model<<' '<<(e.frames.empty()?1:e.frames.size())<<' '<<e.duration<<' '<<e.delay;
if(e.model==4978)std::cout<<' '<<e.end_scale<<' '<<e.start_scale<<' '<<e.start_scale;
else std::cout<<' '<<e.start_scale<<' '<<e.end_scale<<' '<<e.start_scale;
}std::cout<<'\n';}}
