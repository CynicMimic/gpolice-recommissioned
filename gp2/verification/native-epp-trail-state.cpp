#include "effects.hpp"
#include <iostream>
#include <sstream>
using namespace woj::mission;
int main(){std::string line;unsigned count=0;while(std::getline(std::cin,line)){
 std::istringstream in(line);int type,layer,age,duration,cycles,lo,hi,blo,bhi,initial,target,total,cycle,scale,frame;
 in>>type>>layer>>age>>duration>>cycles>>lo>>hi>>blo>>bhi>>initial>>target>>total>>cycle>>scale>>frame;
 std::vector<MeshEffect> effects;unsigned seed=1;epp_trail_effects(effects,{}, {},type,3000,seed);const auto& e=effects[layer];
 const auto base=type==1?3087:3067;const int model=base+(frame<10?frame/2:frame-5);
 if(e.duration!=total||e.scale(age)!=scale||e.frame(age)!=model||e.start_scale!=initial||e.end_scale!=initial-(bhi-blo)||cycles!=int(e.cycles)||cycle!=duration||target!=blo){std::cerr<<"Mismatch row "<<count<<'\n';return 1;}++count;
 }std::cout<<"super_epp_cycle_scale_frames "<<count<<" matches\n";
}
