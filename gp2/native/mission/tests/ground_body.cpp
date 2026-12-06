#include "../ground_body.hpp"
#include <iostream>
int main(int argc,char**argv) {
 if(argc!=2)return 2;auto t=woj::mission::load_steering_tables(argv[1]);
 using namespace woj::mission::steering;GroundBody b;int clearance,distance;bool grounded;Vector normal,velocity;
 while(std::cin>>b.yaw>>b.roll>>b.pitch>>clearance>>grounded>>distance) {
  for(int&v:normal)std::cin>>v;for(int&v:velocity)std::cin>>v;
  b.update(t,clearance,distance,normal,velocity,grounded);
  std::cout<<b.yaw<<' '<<b.roll<<' '<<b.pitch<<' '<<grounded;
  for(int v:velocity)std::cout<<' '<<v;for(int v:b.orientation)std::cout<<' '<<v;std::cout<<'\n';
 }
}
