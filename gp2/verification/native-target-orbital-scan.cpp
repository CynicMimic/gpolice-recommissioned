#include "target_hud.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int x,y,radius,depth,aspect,n=0;while(std::cin>>x>>y>>radius>>depth>>aspect){const auto l=orbital_scan_lines(x,y,radius,depth,aspect);for(int actual:{l[0].x0,l[0].y0,l[0].x1-l[0].x0,l[2].y0-l[0].y0}){int expected;std::cin>>expected;if(actual!=expected){std::cerr<<n<<" got "<<actual<<" expected "<<expected<<'\n';return 1;}}++n;}std::cout<<"PASS "<<n<<" original orbital scan rectangles\n";return n?0:2;}
