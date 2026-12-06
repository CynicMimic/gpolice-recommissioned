#include "target_scan.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int health,maximum,now,n=0;TargetHitFeedback h;
while(std::cin>>health>>maximum>>h.percentage>>h.clock>>now>>h.active){h.sample(health,maximum,now);for(int actual:{h.percentage,h.clock,int(h.active)}){int expected;std::cin>>expected;if(actual!=expected){std::cerr<<n<<" got "<<actual<<" expected "<<expected<<'\n';return 1;}}++n;}
std::cout<<"PASS "<<n<<" original hit percentage transitions\n";return n?0:2;}
