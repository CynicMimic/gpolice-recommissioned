#include "../vehicle_raptor_npc.hpp"
#include <iostream>
int main(){int now;unsigned random;while(std::cin>>now>>random)std::cout<<now+woj::mission::raptor_initial_delay(random)<<'\n';}
