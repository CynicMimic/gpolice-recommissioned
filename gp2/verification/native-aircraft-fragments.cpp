#include "fragments.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
 if(argc!=2)return 2;const auto t=load_steering_tables(argv[1]);
 int primary,role,space;unsigned seed;
 while(std::cin>>primary>>role>>space>>seed) {
  FragmentGeometry g;g.group=0x400;steering::Vector origin{},blast{},velocity{};steering::Matrix basis{};
  for(auto& x:g.centre)std::cin>>x;for(auto& x:origin)std::cin>>x;for(auto& x:blast)std::cin>>x;
  for(auto& x:velocity)std::cin>>x;for(auto& x:basis){int n;std::cin>>n;x=n;}
  Fragment f;const bool okay=launch_fragment(f,t,1,primary>0?0x10400:0,g,origin,basis,blast,velocity,1000,seed,primary>=0,aircraft_fragment_profile(role,space));
  std::cout<<okay<<' '<<seed;
  if(okay){for(auto x:f.position)std::cout<<' '<<x;for(auto x:f.velocity)std::cout<<' '<<x;
   std::cout<<' '<<f.deadline;for(auto x:f.spin.angles)std::cout<<' '<<x;for(auto x:f.spin.rates)std::cout<<' '<<x;
   std::cout<<' '<<f.spin.gravity;
   for(int step=1;step<=8;++step) {
    advance_fragment(f,t,1000+step*21,step%3!=0);
    for(auto x:f.spin.angles)std::cout<<' '<<x;
    for(auto x:f.basis)std::cout<<' '<<x;
    std::cout<<' '<<f.velocity[1]<<' '<<f.spin.gravity;
   }
  }
  std::cout<<'\n';
 }
}
