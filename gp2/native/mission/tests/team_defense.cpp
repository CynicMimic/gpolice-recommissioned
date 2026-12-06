#include "../team_defense.hpp"
#include <iostream>
int main() {
    int count,leader,threat,strength;
    char mode;
    while(std::cin>>mode>>count>>leader>>threat>>strength) {
        std::vector<woj::mission::steering::Defender> members(count);
        for(auto& d:members)std::cin>>d.id>>d.actor_class>>d.strength>>d.command>>d.target>>d.leader;
        if(mode=='R') {woj::mission::steering::release_defenders(members,leader,threat);std::cout<<0;}
        else std::cout<<woj::mission::steering::allocate_defenders(members,leader,threat,strength);
        for(const auto& d:members)std::cout<<' '<<d.leader<<' '<<d.target<<' '<<d.assigned<<' '<<d.pending_target;
        std::cout<<'\n';
    }
}
