#include "missile_trail.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
 if(argc!=2)return 2;auto tables=load_steering_tables(argv[1]);int type,phase,visible,age,speed;
 while(std::cin>>type>>phase>>visible>>age>>speed) {
  Vec3 origin,previous;std::array<int,3> drift;std::cin>>origin.x>>origin.y>>origin.z>>previous.x>>previous.y>>previous.z;for(int& v:drift)std::cin>>v;
  std::vector<MeshEffect> effects;if(phase==3 && visible)missile_trail_effects(effects,type,origin,previous,drift,age,speed,123,tables);
  std::cout<<effects.size()<<'\n';
  for(const auto&e:effects) {
   std::cout<<e.duration<<' '<<e.start_scale<<' '<<e.end_scale<<' '<<e.origin.x<<' '<<e.origin.y<<' '<<e.origin.z;
   for(int v:e.velocity)std::cout<<' '<<v;for(int v:e.basis)std::cout<<' '<<v;
   if(e.frames.empty())std::cout<<' '<<e.model;else for(int v:e.frames)std::cout<<' '<<v;std::cout<<'\n';
  }
 }
}
