#include "../ground_placement.hpp"
#include <iostream>
int main() {int y,lower,scale,distance;while(std::cin>>y>>lower>>scale>>distance)
 std::cout<<woj::mission::steering::placed_turret_height(y,-lower*scale/256,distance)<<'\n';}
