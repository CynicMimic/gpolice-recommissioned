#include "flight.hpp"
#include "missile_trail.hpp"
#include "projectile_visual.hpp"
#include "effect_visibility.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=2)return 2;auto tables=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");
 unsigned fields=0,emitted=0;
 for(int type:{1,3,7,11,12,13,15,18}) {
  FlightWorld world;world.math_tables=&tables;world.domain={{-1e9,-1e9,-1e9},{1e9,1e9,1e9}};
  Flight flight;flight.spawn({0,100000,0},0);
  FlightProjectile shot{FlightWeapon::missile,{0,100000,20000},{0,0,50000.*1040/256},10,-1};
  shot.type=type;shot.age=1;shot.ignition=.1;shot.cruise=50000.*1040/256;shot.guide_period=1;shot.phase=3;
  shot.launch_pose={16384,0,0,0,16384,0,0,0,16384};shot.trail_previous=shot.position;flight.projectiles.push_back(shot);
  auto previous=shot.position;int visible_updates=0;
  for(int n=0;n<40;++n) {
   const bool visible=(n/10)%2;world.effect_visible=[&](Vec3,int,int){return visible;};
   const auto position=flight.projectiles.at(0).position;flight.step(.02,{},world);++fields;
   if(flight.projectiles.size()!=1)throw std::runtime_error("Unexpected flight termination");
   if(flight.emissions.size()!=(visible?1u:0u))throw std::runtime_error("Hidden missile emitted or visible missile missed");
   if(visible) {
    const auto& e=flight.emissions[0];
    if(e.previous.x!=previous.x||e.previous.y!=previous.y||e.previous.z!=previous.z||
       e.position.x!=position.x||e.position.y!=position.y||e.position.z!=position.z)
        throw std::runtime_error("Hidden interval overwrote prior trail endpoint");
    if(type!=3 && type!=12 && type!=15)previous=position;
    ++visible_updates;++emitted;
   }
   if(flight.projectiles[0].exhaust_visible_updates!=visible_updates)throw std::runtime_error("Hidden exhaust advanced");
  }
  world.effect_visible={};flight.step(.02,{},world);
  if(flight.emissions.size()!=1||flight.projectiles[0].exhaust_visible_updates!=visible_updates+1)
      throw std::runtime_error("Standalone fixture default is not visible");
 }
 const steering::Matrix identity{16384,0,0,0,16384,0,0,0,16384};
 for(bool space:{false,true}) {
  const auto view=effect_view({},identity,space);
  if(!view.visible({0,0,20000},1000)||view.visible({0,0,-20000},1000)||view.visible({100000,0,20000},1000))
      throw std::runtime_error("Presentation camera cull disagreement");
 }
 std::cout<<"visibility_fields "<<fields<<" visible_emissions "<<emitted<<" standalone_defaults 8 camera_classifications 6\n";
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
