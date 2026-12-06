#include "effects.hpp"
#include <iostream>
int main(){unsigned age,duration,delay,frames,cases=0;int expected;
 while(std::cin>>age>>duration>>delay>>frames>>expected){const int actual=age<delay ? -1 : int(woj::mission::effect_frame(age-delay,frames,duration));if(actual!=expected){std::cerr<<"Effect frame mismatch "<<cases<<' '<<actual<<' '<<expected<<'\n';return 1;}++cases;}
 std::cout<<cases<<" original delayed effect frame cases matched\n";return cases?0:1;}
