#include "steering.hpp"
#include "aircraft_schedule.hpp"
#include <iostream>
using namespace woj::mission::steering;
int main(){int space,base,clock,phase,deadline,cases=0;unsigned seed,expected;while(std::cin>>space>>base>>clock>>seed>>phase>>deadline>>expected){const int counter=(next_random(seed)&31)+5;const int when=clock+aircraft_initial_delay(space,base,next_random(seed));if(counter!=phase||when!=deadline||seed!=expected){std::cerr<<"Mismatch "<<cases<<'\n';return 1;}++cases;}std::cout<<"PASS "<<cases<<" original two-draw aircraft constructors\n";return cases==2048?0:2;}
