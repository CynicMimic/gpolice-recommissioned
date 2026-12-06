#include "mission_files.hpp"
#include "world.hpp"
#include <iostream>
#include <map>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try{
 if(argc<2)return 2;
 int total=0;
 for(int arg=1;arg<argc;++arg){
  auto assets=std::filesystem::path(argv[arg]);auto files=load_mission_files(assets);auto script=files.script;
  for(int i=1,n=mission_half(script,4),table=mission_word(script,16);i<n;++i){int p=mission_word(script,table+4*i);script[p+2]=script[p+3]=0;}
  auto tables=load_steering_tables(assets/"steering.bin");auto data=load_world(assets/"world.bin");FlightWorld world;world.retail=&data.collision;world.weapon_assets=WeaponAssets::load(assets/"player-weapons.bin");world.ground_height=[&](double x,double z){return data.regions[0].ground_at(x,z);};for(auto&r:data.regions)world.dome_domains.push_back(r.domain);
  Scenario inventory(script,files.objectives,files.profiles,&world);std::map<int,int> selected;
  for(const auto&a:inventory.actors)if(a.actor_class==4 && (ground_turrets(a.steering.type,a.steering.profile_flags)[0].row || a.model==3942))selected.emplace(a.steering.type,a.id);
  for(auto[type,id]:selected){
   Scenario game(script,files.objectives,files.profiles,&world);game.cinematic=true;game.setSteeringTables(tables);for(auto&a:game.actors)a.active=false;
   auto&a=game.actors[id];auto&target=game.actors[game.player_id];a.active=true;a.hull=a.max_hull;a.order=2;a.target=target.id;target.active=true;target.hull=target.max_hull=100000000;target.order=0;target.target=-1;
   target.position=a.position;target.position.z+=12000;target.position.y+=1000;
   if(a.model!=3942){a.ground_mode=22;a.ground_target=id;}
   std::map<int,int> launches;bool mining_damage=false,heavy_missile=false;
   int stopped_launches=0;for(int f=0;f<350;++f){if(f==175 && a.model!=3942)a.ground_mode=3;game.tick(.02,target.position,&world);for(const auto&event:game.roundLaunches()){++launches[int(event.weapon)];if(f>=175)++stopped_launches;}for(const auto& impact:game.impacts())heavy_missile|=impact.weapon==FlightWeapon::missile&&impact.type==5;for(const auto&r:game.rounds())if(r.shooter==id){mining_damage|=r.weapon==FlightWeapon::laser&&r.damage==50;heavy_missile|=r.weapon==FlightWeapon::missile&&r.type==5&&r.phase==3;}}
   if(launches.empty())throw std::runtime_error("No source weapon launched for type"+std::to_string(type));
   const auto spec=ground_turrets(type,a.steering.profile_flags)[0];if(spec.row && !stopped_launches)throw std::runtime_error("Stopped parent suppressed independent child schedule");if(spec.row==10&&!mining_damage)throw std::runtime_error("Mining laser50damage missing");if((spec.row==5||a.model==3942)&&!heavy_missile)throw std::runtime_error("Source straight missile5 missing");
   std::cout<<files.title<<" actor "<<id<<" type "<<type<<" child_row "<<spec.row<<" launches";for(auto[w,n]:launches)std::cout<<' '<<w<<':'<<n;std::cout<<" stopped_half_launches "<<stopped_launches<<'\n';++total;
  }
 }
 if(total<4)throw std::runtime_error("Insufficient ground family coverage");std::cout<<"ground_weapon_families "<<total<<'\n';
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
