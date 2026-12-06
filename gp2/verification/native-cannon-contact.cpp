#include "impact_effects.hpp"
#include <iostream>
using namespace woj::mission;
int main(){for(int actor:{0,1})for(int player:{0,1})for(int type:{0,1,7,11,17,18,19,20}){if(player && type==11)continue;FlightImpact hit;hit.weapon=FlightWeapon::cannon;hit.type=type;hit.actor_id=actor?4:-1;std::vector<MeshEffect> effects;cannon_contact_effects(effects,hit,123,player);std::cout<<actor<<' '<<player<<' '<<type;for(const auto&e:effects)std::cout<<' '<<e.model<<' '<<e.duration<<' '<<e.start_scale<<' '<<e.end_scale;std::cout<<'\n';}}
