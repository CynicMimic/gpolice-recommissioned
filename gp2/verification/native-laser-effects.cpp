#include "laser_effects.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){const unsigned value=argc>1?std::stoul(argv[1]):0;const steering::Matrix basis{16384,0,0,0,16384,0,0,0,16384};for(int actor:{0,1})for(int type:{10,12,16,24}){FlightImpact hit;hit.weapon=FlightWeapon::laser;hit.type=type;hit.actor_id=actor?4:-1;std::vector<MeshEffect> effects;laser_contact_effects(effects,hit,123,true,basis,[&]{return value;});for(const auto&e:effects){std::cout<<actor<<' '<<type<<' '<<e.model<<' '<<e.duration<<' '<<e.start_scale<<' '<<e.end_scale;for(int v:e.velocity)std::cout<<' '<<v;std::cout<<'\n';}}}
