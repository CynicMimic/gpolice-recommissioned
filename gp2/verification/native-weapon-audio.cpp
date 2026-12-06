#include "weapon_audio.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int mode;while(std::cin>>mode){std::vector<WeaponSound> sounds;
 if(mode==0){int weapon,type,actor,age,player;unsigned random;std::cin>>weapon>>type>>actor>>age>>player>>random;FlightImpact h;h.weapon=FlightWeapon(weapon);h.type=type;h.actor_id=actor?4:-1;h.age_clock=age;sounds=contact_weapon_sounds(h,player,random);}
 if(mode==1){int vehicle,effect,type,index,begin;std::cin>>vehicle>>effect>>type>>index>>begin;WeaponRequest r{WeaponEffect(effect),Muzzle::cannon,type};r.salvo_index=index;sounds=launch_weapon_sounds(PlayerVehicle(vehicle),r,begin);}
 if(mode==2){int vehicle,primary;std::cin>>vehicle>>primary;auto s=primary_weapon_sound(PlayerVehicle(vehicle),primary);if(s.resource)sounds.push_back(s);}
 std::cout<<sounds.size();for(auto s:sounds)std::cout<<' '<<s.resource<<' '<<s.volume<<' '<<s.pitch;std::cout<<'\n';
}}
