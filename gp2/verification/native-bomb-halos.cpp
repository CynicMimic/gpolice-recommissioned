#include "projectile_visual.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int type,age;while(std::cin>>type>>age){for(const auto& h:bomb_halos(type,age))if(h.model)std::cout<<h.model<<' '<<h.scale<<' '<<h.x<<' '<<h.y<<' '<<h.z<<' ';std::cout<<'\n';}}
