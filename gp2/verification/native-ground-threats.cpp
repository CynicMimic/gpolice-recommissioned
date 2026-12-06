#include "mission_files.hpp"
#include "world.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try{
 if(argc!=2)return 2;const auto assets=std::filesystem::path(argv[1]);auto files=load_mission_files(assets);auto profiles=files.profiles;profiles.at(1414)[0]=(profiles.at(1414)[0]&~3)|1;auto tables=load_steering_tables(assets/"steering.bin");auto data=load_world(assets/"world.bin");FlightWorld world;world.retail=&data.collision;world.ground_height=[](double,double){return 0.;};world.weapon_assets=WeaponAssets::load(assets/"player-weapons.bin");for(auto&r:data.regions)world.dome_domains.push_back(r.domain);
 Scenario::Bytes script(4096);auto w=[&](int at,int value){for(int k=0;k<4;++k)script.at(at+k)=unsigned(value)>>(8*k);};constexpr int objects=32,events=800,table=864;auto obj=[](int id){return objects+80*id;};script[0]=5;script[4]=3;w(8,objects);w(12,table);w(16,table);
 for(int i=0;i<5;++i){int p=obj(i);w(p,i<4?obj(i+1):0);w(p+4,i);script[p+9]=i==1?4:i==2?16:0;w(p+12,i==1?6689:3038);w(p+16,i==1?6690:0);w(p+20,i==1?6691:0);w(p+28,200000);w(p+32,10000);w(p+36,200000+10000*i);w(p+64,i==1?139:0);}
 for(bool escort:{false,true}){
  int cursor=900;auto event=[&](int index,const std::vector<std::vector<int>>&actions){int at=events+16*index;w(table+index*4,at);script[at]=index;script[at+3]=actions.size();w(at+8,cursor);int refs=cursor;cursor+=actions.size()*4;for(size_t i=0;i<actions.size();++i){w(refs+4*i,cursor);for(int v:actions[i]){w(cursor,v);cursor+=4;}}};
  event(0,{{5,obj(0)}});std::vector<std::vector<int>> actions{{5,obj(1)},{5,obj(2)},{5,obj(3)},{22,obj(1),obj(1)},{2,obj(1),obj(2)},{39,obj(0),obj(1)},{39,obj(3),obj(2)}};if(escort)actions.push_back({3,obj(1),obj(2)});event(1,actions);event(2,{});
  Scenario game(script,files.objectives,profiles,&world);game.cinematic=true;game.setSteeringTables(tables);game.tick(.02,game.actors[0].position,&world);
  auto& a=game.actors[1];const int expected=escort?3:0;if(!a.ground_turret[0].initialized || a.ground_turret[0].target!=expected)throw std::runtime_error("Source aggressor-link precedence missing");
  for(auto& actor:game.actors)if(actor.id!=1)actor.active=false;
  for(int i=0;i<100;++i)game.tick(.02,{},&world);
  if(a.ground_turret[0].target!=-1)throw std::runtime_error("Removed child target retained");
  std::cout<<(escort?"escorted":"own")<<" aggressor overrides assigned attack; inactive target released\n";
 }
 // Original slow variant mutates the shared row rather than a private period.
 script[obj(1)+11]=1;script[obj(2)+9]=4;script[obj(2)+11]=1;w(obj(2)+12,6689);w(obj(2)+16,6690);w(obj(2)+20,6691);w(obj(2)+64,139);
 Scenario slow(script,files.objectives,profiles,&world);
 const auto& first=slow.actors[1].ground_turret[0];const auto& second=slow.actors[2].ground_turret[0];
 if(!first.initialized || first.last!=0 || first.next<675 || first.next>1244 || second.last!=0 || second.next<1275 || second.next>1844)throw std::runtime_error("Shared slow-turret constructor cadence missing");
 std::cout<<"Appear clocks and repeated heavy constructor100->400->1000 passed\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
