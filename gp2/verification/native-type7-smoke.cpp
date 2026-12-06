#include "smoke_effects.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
 if(argc!=2)return 2;auto tables=load_steering_tables(argv[1]);int space;unsigned seed;
 while(std::cin>>space>>seed) {
  Vec3 origin;std::cin>>origin.x>>origin.y>>origin.z;steering::Matrix basis,incoming;
  for(auto& v:basis){int x;std::cin>>x;v=x;}for(auto& v:incoming){int x;std::cin>>x;v=x;}
  std::vector<MeshEffect> effects;auto random=[&]{seed=seed*12345u+1u;return seed&32767;};
  type7_contact_effects(effects,origin,basis,incoming,123,tables,space,random);
  std::cout<<effects.size()<<' '<<seed<<'\n';
  for(const auto&e:effects) {
   std::cout<<e.model<<' '<<(e.frames.empty()?1:e.frames.size())<<' '<<e.duration<<' '<<e.delay<<' '<<e.start_scale<<' '<<e.end_scale<<' '<<e.origin.x<<' '<<e.origin.y<<' '<<e.origin.z;
   for(int v:e.velocity)std::cout<<' '<<v;for(int v:e.basis)std::cout<<' '<<v;
   for(int v:e.fade_rgb)std::cout<<' '<<(e.fade?v:0);std::cout<<'\n';
  }
 }
}
