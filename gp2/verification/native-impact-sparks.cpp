#include "effects.hpp"
#include <iostream>
#include <sstream>
using namespace woj::mission;
int main(){std::string line;unsigned count=0;while(std::getline(std::cin,line)){
 std::istringstream in(line);int family,n;unsigned seed;Vec3 p;std::array<int,3> drift;
 in>>family>>seed>>p.x>>p.y>>p.z>>drift[0]>>drift[1]>>drift[2]>>n;
 std::vector<MeshEffect> effects;impact_sparks(effects,p,drift,family,3000,seed);
 if(int(effects.size())!=n)return 1;
 for(auto& e:effects){int model,duration,delay,lo,hi,initial,flags;Vec3 pos;std::array<int,3> v;
  in>>model>>pos.x>>pos.y>>pos.z>>v[0]>>v[1]>>v[2]>>duration>>delay>>lo>>hi>>initial>>flags;
  if(model!=e.model||pos.x!=e.origin.x||pos.y!=e.origin.y||pos.z!=e.origin.z||v!=e.velocity||duration!=e.duration||delay!=e.delay||lo!=e.end_scale||hi!=e.start_scale||initial!=e.start_scale||flags!=0x2084||!e.gravity||!e.budgeted){std::cerr<<"Mismatch row "<<count<<'\n';return 1;}}
 ++count;
 }
 std::vector<MeshEffect> limited;unsigned seed=5;for(int i=0;i<10;++i)impact_sparks(limited,{}, {},0,3000,seed);
 if(limited.size()!=35)return 1;
 update_mesh_effects(limited,4200);if(!limited.empty())return 1;
 std::cout<<"original_spark_descriptors "<<count<<" matches; particle_cap 35; expiry passed\n";
}
