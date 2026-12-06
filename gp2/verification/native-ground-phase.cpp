#include "mission_files.hpp"
#include "world.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=2)return 2;
 auto require=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
 for(unsigned clock=0;clock<104000;++clock){auto field=next_ground_body_field(clock);require(!(field&1)&&pal_clock(field)>clock&&pal_clock(field-2)<=clock,"Shared body phase boundary");}
 auto files=load_mission_files(argv[1]);auto tables=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");
 RoadMap::Region region;region.width=region.height=32;region.cells.resize(32*32);tables.roads.regions={region};
 CollisionData collision;FlightWorld world;world.retail=&collision;world.math_tables=&tables;world.ground_height=[](double,double){return 0.;};
 Scenario::Bytes script(4096);auto w=[&](int at,int v){for(int k=0;k<4;++k)script.at(at+k)=unsigned(v)>>(8*k);};
 constexpr int objects=32,events=800,table=864;auto obj=[](int id){return objects+80*id;};script[0]=5;script[4]=4;w(8,objects);w(12,table);w(16,table);
 for(int i=0;i<5;++i){int at=obj(i);w(at,i==4?0:obj(i+1));w(at+4,i);script[at+9]=i?4:1;w(at+12,3038);w(at+28,100000+i*10000);w(at+32,50000);w(at+36,100000);w(at+64,i?139:1);}
 int cursor=1000;auto event=[&](int index,int test,const std::vector<int>& params,const std::vector<std::vector<int>>& actions){int at=events+16*index;w(table+index*4,at);script[at]=index;script[at+2]=test;script[at+3]=actions.size();w(at+4,cursor);for(int v:params){w(cursor,v);cursor+=4;}w(at+8,cursor);int refs=cursor;cursor+=actions.size()*4;for(std::size_t i=0;i<actions.size();++i){w(refs+4*i,cursor);for(int v:actions[i]){w(cursor,v);cursor+=4;}}};
 event(0,0,{},{{5,obj(0)}});event(1,0,{},{{5,obj(1)},{0,events+32},{0,events+48}});event(2,1,{1,0},{{5,obj(2)}});event(3,1,{2,0},{{5,obj(3)}});
 Scenario s(script,files.objectives,files.profiles,&world);s.cinematic=true;
 int checked=0;
 for(int field=1;field<=125;++field){s.tick(.02,{},&world);for(int id=1;id<=3;++id){const auto&a=s.actors[id];if(!a.active)continue;require(a.ground_spawn_ready,"Missing late appearance constructor");require(a.ground_body_clock==int(pal_clock(a.ground_body_field)),"Actor-local phase survived actual Appear");require(!(a.ground_body_field&1),"Body left shared phase");++checked;}
  const auto before=s.actors;const auto clock=s.source_clock();s.tick(0,{},&world);require(clock==s.source_clock(),"Zero-time tick advanced clock");for(int id=1;id<=3;++id)require(s.actors[id].ground_body_clock==before[id].ground_body_clock&&s.actors[id].position.y==before[id].position.y,"Zero-time tick advanced body");
 }
 require(s.actors[2].ground_spawn_clock==1000&&s.actors[3].ground_spawn_clock==2000,"Timer fixture did not create late actors");
 std::cout<<"PASS 104000 strict phase boundaries; "<<checked<<" actual initial/1000/2000-clock Appear states; zero-time body stability\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
