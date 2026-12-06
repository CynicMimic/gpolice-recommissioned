#include "urban_sky.hpp"
#include <iostream>
int main(int argc,char**argv) {
 if(argc!=2)return 2;
 auto tables=woj::mission::load_steering_tables(argv[1]);int pitch,roll,height,r,g,b;unsigned cases=0;
 while(std::cin>>pitch>>roll>>height>>r>>g>>b) {
  const auto sky=woj::mission::urban_sky(tables,pitch,roll,height,{std::uint8_t(r),std::uint8_t(g),std::uint8_t(b)});
  int expected[7];for(int& v:expected)std::cin>>v;
  const int actual[]={sky.top_left,sky.top_right,sky.bottom_left,sky.bottom_right,sky.colour[0],sky.colour[1],sky.colour[2]};
  for(int k=0;k<7;++k)if(actual[k]!=expected[k]){std::cerr<<"Sky mismatch "<<cases<<' '<<k<<' '<<actual[k]<<' '<<expected[k]<<'\n';return 1;}
  ++cases;
 }
 std::cout<<cases<<" original sky gradient cases matched\n";return cases?0:1;
}
