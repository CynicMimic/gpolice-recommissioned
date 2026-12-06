#include "mission_files.hpp"
#include "world.hpp"
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 std::set<std::pair<int,bool>> seen;
 for(int arg=1;arg<argc;++arg) {
  auto assets=std::filesystem::path(argv[arg]);auto files=load_mission_files(assets);auto script=files.script;
  for(int i=1,n=mission_half(script,4),table=mission_word(script,16);i<n;++i){int p=mission_word(script,table+4*i);script[p+2]=script[p+3]=0;}
  auto tables=load_steering_tables(assets/"steering.bin");auto data=load_world(assets/"world.bin");FlightWorld world;world.retail=&data.collision;world.space=!data.sky.stars.empty();world.weapon_assets=WeaponAssets::load(assets/"player-weapons.bin");world.ground_height=[&](double x,double z){return data.regions[0].ground_at(x,z);};for(auto&r:data.regions)world.dome_domains.push_back(r.domain);
  Scenario inventory(script,files.objectives,files.profiles,&world);
  for(const auto& example:inventory.actors) {
   if(example.actor_class!=5 || !placed_turret_supported(placed_turret_row(example.steering.type)) || !seen.insert({example.steering.type,world.space}).second)continue;
   Scenario game(script,files.objectives,files.profiles,&world);game.cinematic=true;game.setSteeringTables(tables);for(auto&a:game.actors)a.active=false;
   auto&a=game.actors[example.id];auto&target=game.actors[game.player_id];a.active=true;a.hull=a.max_hull;a.order=0;a.target=-1;a.yaw=0;a.position.y+=30000;a.ground_turret={};target.active=true;target.hull=target.max_hull=100000000;target.order=0;target.target=-1;target.actor_class=6;target.requires_scan=false;target.side=0;if(!((a.steering.type>=16 && a.steering.type<32)||a.steering.type==68||a.steering.type==69))while(target.side<4 && !(a.steering.placed_flags&(1<<target.side)))++target.side;
   if(target.side==4)throw std::runtime_error("Fixture lacks authored target mask");
   target.position=a.position;target.position.z+=12000;target.position.y+=1000;
   std::map<int,int> launches;int selected=-1;bool changed=false,special_round=false;
   for(int f=0;f<350;++f){game.tick(.02,target.position,&world);for(const auto&e:game.roundLaunches()){++launches[int(e.weapon)];if(!e.turret)throw std::runtime_error("Missing turret audio/flash tag");if(e.special_cannon!=(placed_turret_row(a.steering.type)==2))throw std::runtime_error("Wrong special cannon audio tag");}if(a.ground_turret[0].target>=0)selected=a.ground_turret[0].target;changed|=a.ground_turret[0].pitch!=-15000;for(const auto&r:game.rounds())if(r.shooter==a.id && placed_turret_row(a.steering.type)==2 && r.age_clock<21){
    const int speed=world.space?80000:40000;for(int k=0;k<3;++k){const auto v=k==0?r.velocity.x:k==1?r.velocity.y:r.velocity.z;const double want=(int((std::int64_t(speed)*r.launch_pose[6+k])>>14)+(world.space?world.relative_motion[k]:0))*1040./256;if(std::abs(v-want)>.0001)throw std::runtime_error("Wrong special cannon speed");}
    if(r.type!=(world.space?21:1)||r.damage!=(world.space?400:63)||r.remaining<.9||r.remaining>(world.space?1250.:1000.)/1040.)throw std::runtime_error("Wrong special cannon packet");special_round=true;
   }}
   const int row=placed_turret_row(a.steering.type);const auto flags=placed_turret_rows[row].flags;
   const int weapon=int(!placed_turret_rotating(row)?row==2?FlightWeapon::cannon:FlightWeapon::laser:flags&0x400?FlightWeapon::missile:flags&0x800?FlightWeapon::laser:FlightWeapon::cannon);
   if(launches.size()!=1 || !launches.count(weapon) || selected!=target.id || (placed_turret_rotating(row)&&!changed) || (row==2&&!special_round))throw std::runtime_error("Placed turret selection/fire failed type "+std::to_string(a.steering.type));
   int disabled=0;a.disabled=true;for(int f=0;f<50;++f){game.tick(.02,target.position,&world);disabled+=game.roundLaunches().size();}if(disabled)throw std::runtime_error("Disabled turret fired");
   std::cout<<files.title<<" actor "<<a.id<<" model "<<a.model<<" raw "<<a.steering.type<<" row "<<row<<" orbital "<<world.space<<" weapon "<<weapon<<" launches "<<launches.at(weapon)<<" target "<<selected<<" hull "<<a.max_hull<<'\n';
  }
 }
 if(seen.size()<16)throw std::runtime_error("Incomplete placed turret families");
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
