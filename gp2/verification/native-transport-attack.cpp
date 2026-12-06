#include "transport_attack.hpp"
#include <iostream>
using namespace woj::mission::steering;
int main(){int state,mutual,height,count=0;Vector stored,position,target;while(std::cin>>state){for(auto* v:{&stored,&position,&target})for(auto& x:*v)std::cin>>x;std::cin>>mutual>>height;auto r=transport_attack(state,stored,position,target,mutual,height);int expect;for(int actual:{state,stored[0],stored[1],stored[2],int(r.move),r.point[0],r.point[1],r.point[2]}){std::cin>>expect;if(actual!=expect){std::cerr<<"Transport Attack case "<<count<<" mismatch "<<actual<<" != "<<expect<<'\n';return 1;}}++count;}std::cout<<"PASS "<<count<<" original transport Attack destination/state cases\n";return count?0:2;}
