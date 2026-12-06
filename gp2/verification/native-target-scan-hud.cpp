#include "target_hud.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int mode,aspect,x,y,remaining,age,hit_age,count,n=0;std::array<int,3> colour;
while(std::cin>>mode>>aspect>>x>>y>>remaining>>age>>hit_age>>colour[0]>>colour[1]>>colour[2]>>count){std::vector<LockLine> lines;
if(mode==0){const auto scan=scan_lines(x,y,remaining);lines.assign(scan.begin(),scan.end());}
else lines=hit_lock_lines(x,y,mode==2,age,colour,hit_age,aspect);
if(int(lines.size())!=count){std::cerr<<"count "<<n<<'\n';return 1;}
for(const auto& l:lines)for(int actual:{l.x0,l.y0,l.x1,l.y1,l.colour[0],l.colour[1],l.colour[2]}){int expected;std::cin>>expected;if(actual!=expected){std::cerr<<"packet "<<n<<" mode "<<mode<<" age "<<age<<" got "<<actual<<" expected "<<expected<<'\n';return 1;}}++n;}
std::cout<<"PASS "<<n<<" original scan and hit-feedback packet cases\n";return n?0:2;}
