#include "flight.hpp"
#include "steering.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(int argc,char**argv){
 if(argc!=3)return 2;const auto tables=load_steering_tables(argv[1]);
 FlightWorld world;world.math_tables=&tables;world.weapon_assets=WeaponAssets::load(argv[2]);
 world.targets={{99,{8000,10000,200000},100,true}};
 const auto& p=world.weapon_assets.missiles.at(11);
 require(p.launch_speed==2500 && p.ignition==650 && p.cruise==11000 && p.damage==900 && p.period==100,"Seeker profile changed");
 Flight initial,loaded;initial.spawn({0,10000,0},0);initial.set_vehicle(3038);
 initial.inventory.slots.fill(0);initial.inventory.slots[0]=99;initial.inventory.slots[2]=9;initial.inventory.secondary=2;
 loaded=initial;loaded.inventory.slots[4]=5;
 FlightInput fire;fire.secondary_fire=true;
 int first_powered=0,prior=0;double rails[2]{};
 for(int field=1;field<=60;++field){
  initial.step(.02,fire,world);loaded.step(.02,fire,world);
  require(initial.secondary_shots==loaded.secondary_shots && initial.projectiles.size()==loaded.projectiles.size(),"Initial seeker path differs with other ammunition stocked");
  require(initial.seekers==9-initial.secondary_shots && initial.inventory.slots[2]==initial.seekers,"Seeker ammo/controller diverged");
  if(initial.secondary_shots>prior){rails[prior]=initial.projectiles.back().position.x;prior=initial.secondary_shots;}
  for(size_t i=0;i<initial.projectiles.size();++i){auto&a=initial.projectiles[i];auto&b=loaded.projectiles[i];
   require(a.weapon==FlightWeapon::missile && a.type==11 && a.damage==900 && a.wall_half==100 && a.actor_half==700 && a.guide_period==100,"Seeker bypassed authored projectile metadata");
   require(a.launch_pose==b.launch_pose && a.phase==b.phase && a.guide_next==b.guide_next && a.target_id==99,"Seeker lost original discrete guidance state");
   require(a.position.x==b.position.x && a.position.y==b.position.y && a.position.z==b.position.z && a.velocity.x==b.velocity.x && a.velocity.y==b.velocity.y && a.velocity.z==b.velocity.z,"Initial/full loadout trajectory mismatch");
   if(i==0 && a.phase==3 && !first_powered)first_powered=field;
  }
 }
 require(prior==2 && rails[0]>1000 && rails[1]<-1000,"Seeker rails did not alternate");
 require(first_powered>=39 && first_powered<=42,"Seeker ignored original ignition and callback staging");
 require(initial.projectiles[0].launch_pose[6]!=0,"Powered seeker never steered toward target");
 world.targets.clear();initial.step(11,{},world);require(initial.projectiles.empty(),"Seeker did not expire");
 std::cout<<"Initial/full Havoc loadouts:60 fields identical,2 type11 launches, alternating rails,900 damage,100-clock guidance,powered field "<<first_powered<<",expiry passed\n";
}
