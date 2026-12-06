#include "attached_effects.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
 if(argc!=2)return 2;auto tables=load_steering_tables(argv[1]);unsigned seed;int radius,index;
 while(std::cin>>seed>>radius>>index) {
  Vec3 target;std::cin>>target.x>>target.y>>target.z;std::vector<MeshEffect> effects;
  epp_orbit_effects(effects,7,target,radius,1000,[&]{seed=seed*12345u+1u;return seed&32767;});
  std::cout<<effects.size()<<' '<<seed<<'\n';
  for(const auto&e:effects){std::cout<<e.model<<' '<<e.start_scale<<' '<<e.orbit_radius<<' '<<e.duration;for(int x:e.orbit_angles)std::cout<<' '<<x;for(int x:e.orbit_rates)std::cout<<' '<<x;std::cout<<'\n';}
  auto e=effects[index];for(int k=0;k<4;++k){unsigned now;bool visible;std::cin>>now>>visible>>target.x>>target.y>>target.z;advance_attached_effect(e,now,target,visible,tables);std::cout<<e.origin.x<<' '<<e.origin.y<<' '<<e.origin.z;for(int x:e.orbit_angles)std::cout<<' '<<x;for(int x:e.basis)std::cout<<' '<<x;std::cout<<'\n';}
 }
}
