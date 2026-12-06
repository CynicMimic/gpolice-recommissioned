#include "../placed_turret.hpp"
#include <iostream>
using namespace woj::mission;
int main(){unsigned seed;while(std::cin>>seed){int model=placed_turret_base(steering::next_random(seed));int when=425+steering::next_random(seed)%570;std::cout<<model<<' '<<when<<' '<<seed<<'\n';}}
