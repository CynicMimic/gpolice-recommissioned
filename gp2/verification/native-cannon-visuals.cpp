#include "npc_projectile.hpp"
#include "projectile_visual.hpp"
#include <iostream>

using namespace woj::mission;

int main() {
    int space, player, type, model, scale, count=0;
    while(std::cin>>space>>player>>type>>model>>scale) {
        const int displayed=player?type:npc_projectile_spec(type,space,{}).type;
        const auto visual=cannon_visual(displayed,player);
        if(visual.model!=model || (model && visual.scale!=scale))return 1;
        ++count;
    }
    std::cout<<count<<" original cannon drawable cases matched\n";
    return count!=30;
}
