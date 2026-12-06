#include "model_lighting.hpp"
#include <iostream>
int main() {
 std::array<unsigned,4> d;int radius,r,g,b;unsigned cases=0;
 while(std::cin>>d[0]>>d[1]>>d[2]>>d[3]>>radius>>r>>g>>b) {
  const auto light=woj::mission::craft_light(d);
  if(light.radius!=radius || light.colour!=std::array<int,3>{r,g,b}) {std::cerr<<"Craft light mismatch "<<cases<<'\n';return 1;}
  ++cases;
 }
 std::cout<<cases<<" original craft light descriptors matched\n";return cases?0:1;
}
