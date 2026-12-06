#include "../dome_route.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int count,n,source,destination;while(std::cin>>count>>n>>source>>destination){std::vector<CollisionGate> gates(n);for(auto& g:gates)std::cin>>g.source>>g.destination;std::cout<<dome_route(gates,source,destination,count)<<'\n';}}
