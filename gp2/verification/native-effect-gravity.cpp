#include "effects.hpp"
#include <iostream>
#include <sstream>
using namespace woj::mission;
int main(){std::string line;unsigned count=0;while(std::getline(std::cin,line)){
 std::istringstream in(line);int dt,mode;MeshEffect e;Vec3 p;std::array<int,3> v,f;
 in>>dt>>e.origin.x>>e.origin.y>>e.origin.z>>e.velocity[0]>>e.velocity[1]>>e.velocity[2]>>e.fraction[0]>>e.fraction[1]>>e.fraction[2]>>p.x>>p.y>>p.z>>v[0]>>v[1]>>v[2]>>f[0]>>f[1]>>f[2]>>mode;
 e.last=3000;e.gravity=true;e.advance(3000+dt);
 if(e.origin.x!=p.x||e.origin.y!=p.y||e.origin.z!=p.z||e.velocity!=v||e.fraction!=f||e.gravity!=bool(mode)){std::cerr<<"Mismatch row "<<count<<'\n';return 1;}++count;
 }std::cout<<"original_effect_gravity "<<count<<" matches\n";
}
