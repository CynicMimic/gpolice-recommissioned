#include "lighting.hpp"
#include <iostream>
using namespace woj::mission;
int main(){unsigned start,end,now,n=0;while(std::cin>>start>>end>>now){ScriptLighting s;s.start=start;s.end=end;for(auto* v:{&s.ambient_from,&s.sun_from,&s.ambient,&s.sun})for(auto& x:*v)std::cin>>x;for(auto v:{s.ambient_at(now),s.sun_at(now)})for(auto actual:v){int expected;if(!(std::cin>>expected)||expected!=actual){std::cerr<<"lighting mismatch at "<<n<<"\n";return 1;}}++n;}std::cout<<n<<" original six-channel lighting transitions matched\n";return n?0:1;}
