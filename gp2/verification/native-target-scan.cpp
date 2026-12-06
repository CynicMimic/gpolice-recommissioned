#include "target_scan.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int space,elapsed,current,actor,remaining,count,n=0;
while(std::cin>>space>>elapsed>>current>>actor>>remaining>>count){TargetScan s;s.initialized=true;s.actor=actor;s.remaining=remaining;s.begin(space);
for(int id=0;id<count;++id){TargetProjection t;t.id=id;int known;std::cin>>t.x>>t.y>>t.visible>>known>>t.excluded;s.visit(t,known,current,space,elapsed,space?256:160,128);}
for(int actual:{s.actor,s.remaining,s.draw_actor,s.completed}){int expected;std::cin>>expected;if(actual!=expected){std::cerr<<"scan case "<<n<<" got "<<actual<<" expected "<<expected<<'\n';return 1;}}++n;}
std::cout<<"PASS "<<n<<" original scan list traversals\n";return n?0:2;}
