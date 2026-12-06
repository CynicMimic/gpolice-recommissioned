#include "target_hud.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int space,aspect,x,y,age,n=0;std::array<int,3> colour;while(std::cin>>space>>aspect>>x>>y>>age>>colour[0]>>colour[1]>>colour[2]){for(const auto& line:lock_lines(x,y,space,age,colour,aspect))for(int actual:{line.x0,line.y0,line.x1,line.y1,line.colour[0],line.colour[1],line.colour[2]}){int expected;std::cin>>expected;if(actual!=expected){std::cerr<<"lock HUD packet "<<n<<" got "<<actual<<" expected "<<expected<<'\n';return 1;}}++n;}std::cout<<"PASS "<<n<<" original lock HUD packet cases\n";return n?0:2;}
