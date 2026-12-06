#include "destruction_effects.hpp"
#include <iostream>
using namespace woj::mission;
int main() {
 unsigned seed;
 while(std::cin>>seed) {
  Vec3 origin;std::cin>>origin.x>>origin.y>>origin.z;steering::Matrix basis;std::array<int,3> velocity;
  for(auto& v:basis){int x;std::cin>>x;v=x;}for(auto& v:velocity)std::cin>>v;
  std::vector<MeshEffect> effects;auto random=[&]{seed=seed*12345u+1u;return seed&32767;};
  destruction_sheets(effects,origin,{},123);
  orion_secondary_effects(effects,origin,basis,velocity,123,random);
  std::cout<<effects.size()<<' '<<seed<<'\n';
  for(const auto&e:effects) {
   std::cout<<e.model<<' '<<(e.frames.empty()?1:e.frames.size())<<' '<<e.duration<<' '<<e.delay<<' '<<e.start_scale<<' '<<e.end_scale<<' '<<e.origin.x<<' '<<e.origin.y<<' '<<e.origin.z;
   for(int v:e.velocity)std::cout<<' '<<v;for(int v:e.basis)std::cout<<' '<<v;std::cout<<'\n';
  }
 }
}
