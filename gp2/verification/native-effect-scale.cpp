#include "effects.hpp"
#include <iostream>
int main(){int duration,age,from,to,pulse,scale,shade;unsigned cases=0;
 while(std::cin>>duration>>age>>from>>to>>pulse>>scale>>shade){woj::mission::MeshEffect effect;effect.duration=duration;effect.start_scale=from;effect.end_scale=to;effect.pulse=pulse;effect.fade=true;
 if(effect.scale(age)!=scale || effect.shade(age)!=shade){std::cerr<<"Effect mismatch "<<cases<<" scale "<<effect.scale(age)<<'/'<<scale<<" shade "<<effect.shade(age)<<'/'<<shade<<'\n';return 1;}++cases;}
 std::cout<<cases<<" original effect scale/colour cases matched\n";return cases?0:1;}
