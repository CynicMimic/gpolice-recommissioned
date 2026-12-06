#include "model_lighting.hpp"
#include <iostream>
int main(int argc,char**argv) {
 if(argc!=2)return 2;
 auto tables=woj::mission::load_steering_tables(argv[1]);int heading,height,strength,x,y,z;unsigned cases=0;
 while(std::cin>>heading>>height>>strength>>x>>y>>z) {
  const auto fill=woj::mission::model_fill(tables,heading,height);
  if(fill.strength!=strength || fill.normal!=std::array<int,3>{x,y,z}) {
   std::cerr<<"Model fill mismatch "<<cases<<": "<<fill.strength<<' '<<fill.normal[0]<<' '<<fill.normal[1]<<' '<<fill.normal[2]<<" expected "<<strength<<' '<<x<<' '<<y<<' '<<z<<'\n';return 1;
  }
  ++cases;
 }
 std::cout<<cases<<" original model fill cases matched\n";return cases?0:1;
}
