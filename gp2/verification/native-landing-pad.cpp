#include "landing_pad.hpp"
#include <iostream>
using namespace woj::mission::steering;
int main(){int count,spacing,cases=0;Vector point,expected;while(std::cin>>count>>spacing){for(int&n:point)std::cin>>n;std::vector<Vector> pads(count);for(auto&pad:pads)for(int&n:pad)std::cin>>n;for(int&n:expected)std::cin>>n;if(reserve_landing_pad(point,spacing,pads)!=expected){std::cerr<<"Mismatch "<<cases<<'\n';return 1;}++cases;}std::cout<<"PASS "<<cases<<" original landing pad reservations\n";return cases==1024?0:2;}
