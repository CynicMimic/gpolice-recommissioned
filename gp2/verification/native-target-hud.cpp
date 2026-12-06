#include "target_hud.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int space,aspect,x,y,tx,ty,n=0;while(std::cin>>space>>aspect>>x>>y>>tx>>ty){for(const auto& line:acquisition_lines(x,y,tx,ty,space,aspect))for(int actual:{line.x0,line.y0,line.x1,line.y1,line.green0,line.green1,line.transparent}){int expected;std::cin>>expected;if(actual!=expected){std::cerr<<"HUD packet "<<n<<" got "<<actual<<" expected "<<expected<<'\n';return 1;}}++n;}std::cout<<"PASS "<<n<<" original acquisition HUD packets\n";return n?0:2;}
