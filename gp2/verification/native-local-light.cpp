#include "model_lighting.hpp"
#include <iostream>
int main() {
 int x,y,z,r;unsigned cases=0;
 while(std::cin>>x>>y>>z>>r) {
  std::array<woj::mission::LocalLight,2> slots{};
  for(int i=0;i<6;++i) {
   if(i)std::cin>>x>>y>>z>>r;
   auto next=woj::mission::local_light({x,y,z},{r,{i+1,0,0}});
   woj::mission::select_local_light(slots,next);
  }
  for(int i=0;i<2;++i) {
   int strength,id;std::cin>>strength>>id;
   if(slots[i].strength!=strength || slots[i].colour[0]!=id) {std::cerr<<"Local light mismatch "<<cases<<' '<<i<<'\n';return 1;}
  }
  ++cases;
 }
 std::cout<<cases<<" original local light selection cases matched\n";return cases?0:1;
}
