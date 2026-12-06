#include "cinematic_tail.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int age,expected,n=0;while(std::cin>>age>>expected){const int actual=movie_fade_intensity(10000+age,10000);if(actual!=expected){std::cerr<<n<<" got "<<actual<<" expected "<<expected<<'\n';return 1;}++n;}std::cout<<"PASS "<<n<<" original cinematic fade packets\n";return n?0:2;}
