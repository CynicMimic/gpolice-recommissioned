#include "npc_projectile.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const std::filesystem::path dir=argv[1];
    const auto tables=load_steering_tables(dir/"steering.bin");
    const auto assets=WeaponAssets::load(dir/"player-weapons.bin");
    int descriptor,space,count=0,type,speed,lifetime,damage,half;
    steering::Vector v{};
    while(std::cin>>descriptor>>space>>v[0]>>v[1]>>v[2]>>type>>speed>>lifetime>>damage>>half) {
        const auto spec=npc_projectile_spec(descriptor,space,assets);
        if(spec.weapon!=FlightWeapon::missile || spec.type!=type || spec.damage!=damage ||
           spec.lifetime!=lifetime || spec.half!=half || npc_missile_speed(tables,v,spec.speed)!=speed) {
            std::cerr<<"Mismatch at case "<<count<<"\n";
            return 1;
        }
        ++count;
    }
    std::cout<<count<<" original missile constructor cases matched\n";
    return count==0;
}
