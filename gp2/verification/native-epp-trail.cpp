#include "effects.hpp"
#include <iostream>
#include <sstream>
using namespace woj::mission;
int main(){std::string line;unsigned count=0;while(std::getline(std::cin,line)){
 std::istringstream in(line);int type,n;unsigned seed;Vec3 p;std::array<int,3> v;
 in>>type>>seed>>p.x>>p.y>>p.z>>v[0]>>v[1]>>v[2]>>n;
 std::vector<MeshEffect> effects;epp_trail_effects(effects,p,v,type,3000,seed);
 if(int(effects.size())!=n)return 1;
 for(auto& e:effects){unsigned table,flags;int model,duration,delay,cycles,lo,hi,initial,rotation;Vec3 pos;std::array<int,3> speed;
  in>>table>>model>>pos.x>>pos.y>>pos.z>>speed[0]>>speed[1]>>speed[2]>>duration>>delay>>cycles>>lo>>hi>>initial>>flags>>rotation;
  if(model!=e.model||pos.x!=e.origin.x||pos.y!=e.origin.y||pos.z!=e.origin.z||speed!=e.velocity||duration*cycles!=e.duration||delay!=e.delay||cycles!=int(e.cycles)||(type?initial-((hi>>5)-(lo>>5)):lo)!=e.end_scale||initial!=e.start_scale||flags!=(type?0x100d0004u:4u)||rotation!=e.rotation||(type?e.frames.size()!=25:!e.frames.empty())||e.gravity||e.budgeted)return 1;}
 ++count;
 }std::cout<<"epp_trail_descriptors "<<count<<" matches"<<'\n';
}
