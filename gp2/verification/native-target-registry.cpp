#include "mission_files.hpp"
#include "session.hpp"
#include "world.hpp"
#include "placed_turret.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try{
 auto assets=std::filesystem::path(argv[1]);auto files=load_mission_files(assets);auto tables=load_steering_tables(assets/"steering.bin");
 if(argc>2){SDL_Init(SDL_INIT_AUDIO);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session session(world,assets,audio,false);for(int k=0;k<std::stoi(argv[2]);++k)session.field(0);for(int id:session.scenario.targetRegistry())std::cout<<id<<' ';std::cout<<'\n';return 0;}
 int n;while(std::cin>>n){
  Scenario::Bytes script(16384);auto w=[&](int at,int v){for(int k=0;k<4;++k)script.at(at+k)=unsigned(v)>>(8*k);};
  constexpr int objects=32,events=1200,table=1264;auto obj=[](int id){return objects+80*id;};script[0]=11;script[4]=3;w(8,objects);w(12,table);w(16,table);
  for(int i=0;i<11;++i){int p=obj(i);w(p,i<10?obj(i+1):0);w(p+4,i);script[p+9]=i?5:0;script[p+11]=0x11;w(p+12,i?3930:3038);w(p+28,100000);w(p+32,10000);w(p+36,110000);}
  int cursor=1300;auto event=[&](int index,const std::vector<std::vector<int>>&actions){int at=events+16*index;w(table+index*4,at);script[at]=index;script[at+3]=actions.size();w(at+8,cursor);int refs=cursor;cursor+=actions.size()*4;for(size_t i=0;i<actions.size();++i){w(refs+4*i,cursor);for(int v:actions[i]){w(cursor,v);cursor+=4;}}};
  script[obj(10)+9]=4;w(obj(10)+64,252);
  event(0,{{5,obj(0)}});std::vector<std::vector<int>> actions{{5,obj(10)}};for(int k=0;k<n;++k){int op,id;std::cin>>op>>id;if(op==28)actions.push_back({op,obj(id),obj(0)});else if(op==53)actions.push_back({op,obj(id),obj(0),10,20,30,0});else actions.push_back({op,obj(id)});}event(1,actions);event(2,{});
  Scenario game(script,files.objectives,files.profiles);auto order=game.targetRegistry();if(std::find(order.begin(),order.end(),10)!=order.end())throw std::runtime_error("TRIPWIRE entered target registry");for(int id:order)if(id)std::cout<<id<<' ';std::cout<<'\n';
  std::vector<PlacedTurretTarget> targets;for(int id:order)if(id)targets.push_back({id,0,{100,0,100}});
  int chosen=placed_turret_target(tables,0,0,1,{0,0,0},0,false,0,targets);
  if(chosen!=(targets.empty()?-1:targets.front().id))throw std::runtime_error("Newest-first equal-distance selection failed");
  if(order.size()>1){int id=order.front();game.actors[9].ground_turret[0].target=id;game.damage(id,1000000);if(game.actors[9].ground_turret[0].target!=-1)throw std::runtime_error("Weak emplacement link survived deletion");}
  if(order.size()>1){int id=order.front();event(2,{{6,obj(id)},{5,obj(id)}});script[events+32+2]=1;w(events+32+4,cursor);w(cursor,0);w(cursor+4,0);Scenario replacement(script,files.objectives,files.profiles);replacement.actors[9].ground_turret[0].target=id;replacement.tick(.02,{});if(replacement.actors[9].ground_turret[0].target!=-1 || replacement.targetRegistry().front()!=id)throw std::runtime_error("Same-field reappearance revived weak link");}
 }
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
