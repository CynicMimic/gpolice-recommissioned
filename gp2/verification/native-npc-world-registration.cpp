#include "npc_projectile.hpp"
#include <iostream>
using namespace woj::mission;
int main() {
    int descriptor,x,z,same,registered,count=0;
    while(std::cin>>descriptor>>x>>z>>same>>registered) {
        const auto type=descriptor==1?FlightWeapon::cannon:descriptor==10?FlightWeapon::laser:FlightWeapon::missile;
        if(npc_world_contact(type,{x,900000,z},{},same,1)!=bool(registered))return 1;
        ++count;
    }
    std::cout<<count<<" original world registration cases matched\n";
    return count==0;
}
