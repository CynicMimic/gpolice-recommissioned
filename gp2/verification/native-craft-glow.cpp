#include "effects.hpp"
#include <iostream>
int main() {
 std::array<unsigned,4> d;int count;unsigned cases=0;
 while(std::cin>>d[0]>>d[1]>>d[2]>>d[3]>>count) {
  int actual=0;
  for(int i=0;i<4 && (d[i]&31);++i) {
   const auto glow=woj::mission::craft_glow(d[i],i);if(!glow.model)continue;
   unsigned attachment;int model,minimum,maximum;std::cin>>attachment>>model>>minimum>>maximum;
   if(glow.attachment!=attachment || glow.model!=model || glow.minimum!=minimum || glow.maximum!=maximum) {std::cerr<<"Craft glow mismatch "<<cases<<' '<<i<<'\n';return 1;}
   ++actual;
  }
  if(actual!=count)return 1;
  ++cases;
 }
 std::cout<<cases<<" original craft glow descriptors matched\n";return cases?0:1;
}
