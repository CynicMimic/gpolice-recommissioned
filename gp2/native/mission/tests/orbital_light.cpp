#include "../model_lighting.hpp"
#include <iostream>
int main() {
 using namespace woj::mission;steering::Vector delta;CraftLight light;
 while(std::cin>>delta[0]) {
  std::array<LocalLight,2> slots{};
  for(int n=0;n<6;++n) {
   if(n)std::cin>>delta[0];std::cin>>delta[1]>>delta[2]>>light.radius;for(int&v:light.colour)std::cin>>v;
   select_local_light(slots,local_light(delta,light,true));
  }
  bool first=true;for(const auto&s:slots){if(!first)std::cout<<' ';first=false;std::cout<<s.strength;for(int v:s.colour)std::cout<<' '<<v;for(int v:s.direction)std::cout<<' '<<v;}std::cout<<'\n';
 }
}
