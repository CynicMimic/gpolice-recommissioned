#include "projectile_visual.hpp"
#include <fstream>
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
 if(argc!=2)return 2;std::ifstream f(argv[1]);std::string kind;unsigned count=0;
 while(f>>kind) {
  int type;f>>type;
  if(kind=="missile") {int flags,hrc,srt,scale,glow_scale,glow;f>>flags>>hrc>>srt>>scale>>glow_scale>>glow;auto p=missile_visual(type);int model=srt==5040?5039:srt==5037?5036:0;if(p.model!=model || p.scale!=scale)return 1;}
  else if(kind=="halo") {int phase,flags,model,scale,z;f>>phase>>flags>>model>>scale>>z;auto p=missile_halo(type,phase?3:1);if(p.model!=model || p.scale!=scale || p.z!=z)return 1;}
  else {int model,r,g,b;f>>model>>r>>g>>b;auto p=laser_visual(type,false);if(p.model!=model || p.scale!=256)return 1;auto orbital=laser_visual(type,true);if(orbital.model!=model || orbital.tint!=((r||g||b)?unsigned(0x8000|((r>>3)<<10)|((g>>3)<<5)|(b>>3)):0))return 1;}
  ++count;
 }
 std::cout<<"original_projectile_constructor_cases "<<count<<'\n';return count==72?0:1;
}
