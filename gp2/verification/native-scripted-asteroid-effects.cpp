#include "scripted_asteroid_effects.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char** argv) {
 if(argc!=2)return 2;const auto tables=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");unsigned game,effect,budget;
 while(std::cin>>game>>effect>>budget) {
  Vec3 origin;std::cin>>origin.x>>origin.y>>origin.z;
  auto g=[&]{return steering::next_random(game);};auto r=[&]{return steering::next_random(effect);};
  std::vector<MeshEffect> out;scripted_asteroid_effects(out,origin,12345,tables,g,r,budget);
  std::cout<<out.size()<<' '<<game<<' '<<effect<<'\n';
  for(const auto& e:out) {
   std::cout<<e.model<<' '<<(e.frames.empty()?1:e.frames.size())<<' '<<e.duration<<' '<<e.delay<<' '<<e.start_scale<<' '<<e.end_scale<<' '<<e.origin.x<<' '<<e.origin.y<<' '<<e.origin.z;
   for(auto v:e.velocity)std::cout<<' '<<v;for(auto v:e.basis)std::cout<<' '<<v;
   std::cout<<' '<<e.rotation<<'\n';
  }
 }
}
