#include "npc_projectile.hpp"
#include "projectile_visual.hpp"
#include "weapon_audio.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int space,flags;while(std::cin>>space>>flags){if(space==2){const auto a=npc_launch_sound(FlightWeapon::cannon,0x10000,true,true);std::cout<<a.resource<<' '<<a.volume<<' '<<a.pitch<<'\n';continue;}const auto s=npc_projectile_spec(1,space,{},flags);const auto v=cannon_visual(s.type,false);std::cout<<s.type<<' '<<s.speed<<' '<<s.lifetime<<' '<<s.damage<<' '<<s.half<<' '<<s.wall_half<<' '<<v.model<<' '<<v.scale<<'\n';}}
