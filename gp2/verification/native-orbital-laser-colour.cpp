#include "projectile_visual.hpp"
#include <iostream>
#include <cmath>
using namespace woj::mission;
int main(){int type,shade;while(std::cin>>type>>shade){auto v=laser_visual(type,true);std::cout<<v.tint;for(auto c:projectile_tint(v.tint,shade))std::cout<<' '<<std::lround(c*255);std::cout<<'\n';}}
