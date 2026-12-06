#include "explosive_effects.hpp"
#include "transient_light.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(){try{
 const steering::Matrix identity{16384,0,0,0,16384,0,0,0,16384};
 int cases=0;
 for(bool space:{false,true})for(bool actor:{false,true})for(int type=1;type<=19;++type)for(int age:{199,1000}) {
  FlightImpact hit;hit.weapon=FlightWeapon::missile;hit.type=type;hit.actor_id=actor?7:-1;hit.age_clock=age;hit.presentation_visible=false;
  std::vector<MeshEffect> effects;int draws=0;
  explosive_contact_effects(effects,hit,123,identity,[&]{++draws;return 123;},nullptr,space);
  const int expected=type==17 && age<200 && !actor?2:0;
  if(int(effects.size())!=expected || missile_contact_light(hit,false,123).duration || draws)throw std::runtime_error("Hidden missile emits gated presentation");
  ++cases;
 }
 for(int visible:{-1,0,1}) {
  FlightWorld world;world.domain={{-1000000,-1000000,-1000000},{1000000,1000000,1000000}};
  world.targets.push_back({7,{0,0,600},100});int calls=0;
  if(visible>=0)world.effect_visible=[&](Vec3 p,int model,int scale){if(model!=5036)return visible!=0;++calls;if(p.x || p.y || p.z || scale!=164)throw std::runtime_error("Visibility did not use prior missile body");return visible!=0;};
  Flight flight;flight.position={10000,10000,10000};
  FlightProjectile shot{FlightWeapon::missile,{0,0,0},{0,0,100000},1,-1};shot.type=5;shot.damage=123;shot.actor_half=10;shot.wall_half=10;shot.phase=3;shot.guide_next=100000;
  flight.projectiles.push_back(shot);flight.step(.02,{},world);
  if((visible>=0 && calls!=1) || flight.impacts.size()!=1 || flight.hits.size()!=1 || flight.hits[0].damage!=123 || flight.impacts[0].actor_id!=7 || flight.impacts[0].presentation_visible!=(visible!=0)){std::cerr<<"visibility "<<visible<<" calls "<<calls<<" impacts "<<flight.impacts.size()<<" hits "<<flight.hits.size()<<" projectiles "<<flight.projectiles.size()<<"\n";if(!flight.impacts.empty())std::cerr<<flight.impacts[0].actor_id<<" "<<flight.impacts[0].presentation_visible<<"\n";throw std::runtime_error("Visibility changed contact or damage");}
  // Type5 also samples its halo separately; the callback assertion above must
  // distinguish that optional exhaust query from the body query.
  ++cases;
 }
 std::cout<<"missile_visibility_cases "<<cases<<" damage_preserved 3\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
