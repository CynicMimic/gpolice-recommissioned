#include "aircraft_schedule.hpp"
#include <iostream>
int main(){int space,base,clock,expected,count=0;unsigned random;while(std::cin>>space>>base>>random>>clock>>expected){if(clock+woj::mission::steering::aircraft_initial_delay(space,base,random)!=expected)return 1;++count;}std::cout<<"PASS "<<count<<" original aircraft constructor deadlines\n";return count?0:2;}
