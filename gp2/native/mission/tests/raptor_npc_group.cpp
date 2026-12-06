#include "../target_group.hpp"
#include <iostream>
using namespace woj::mission::steering;
int main(){unsigned seed;int count;while(std::cin>>seed>>count){std::vector<GroupTarget> members(count);for(auto& m:members)std::cin>>m.id>>m.waypoint>>m.active>>m.destroyed;int result=group_target(members,seed);std::cout<<result<<' '<<seed<<'\n';}}
