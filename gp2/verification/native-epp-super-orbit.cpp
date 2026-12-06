#include "attached_effects.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
 if(argc!=2)return 2;auto tables=load_steering_tables(argv[1]);unsigned seed;int radius,pitch;
 while(std::cin>>seed>>radius>>pitch) {
  Vec3 target;std::cin>>target.x>>target.y>>target.z;
  auto e=epp_orbit_effect(7,target,radius,1000,pitch,[&]{seed=seed*12345u+1u;return seed&32767;},true);
  std::cout<<seed<<' '<<e.start_scale<<' '<<e.orbit_radius<<' '<<e.duration<<' '<<e.orbit_period<<' '<<e.orbit_blank;
  for(int x:e.orbit_rates)std::cout<<' '<<x;for(int x:e.orbit_frames)std::cout<<' '<<x;std::cout<<'\n';
  for(int k=0;k<12;++k){unsigned now;bool visible;std::cin>>now>>visible>>target.x>>target.y>>target.z;advance_attached_effect(e,now,target,visible,tables);std::cout<<e.model<<' '<<e.origin.x<<' '<<e.origin.y<<' '<<e.origin.z;for(int x:e.orbit_angles)std::cout<<' '<<x;for(int x:e.basis)std::cout<<' '<<x;std::cout<<'\n';}
 }
}
