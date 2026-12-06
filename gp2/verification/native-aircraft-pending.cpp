#include "mission_files.hpp"
#include "world.hpp"
#include <algorithm>
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try{
 if(argc!=3)return 2;
 for(int route=1;route<=2;++route){
  auto files=load_mission_files(argv[route]);auto script=files.script;auto program=decode_program(script);
  const int table=mission_word(script,16),count=mission_half(script,4);
  for(int i=2;i<count;++i){int e=mission_word(script,table+i*4);script[e+2]=0;script[e+3]=0;}
  auto t=load_steering_tables(std::filesystem::path(argv[route])/"steering.bin");auto data=load_world(std::filesystem::path(argv[route])/"world.bin");
  FlightWorld world;world.space=route==2;world.retail=&data.collision;world.math_tables=&t;
  world.ground_height=[&](double x,double z){return data.regions.empty()?0:data.regions[0].ground_at(x,z);};
  for(auto&r:data.regions)world.dome_domains.push_back(r.domain);
  Scenario s(script,files.objectives,files.profiles,&world);s.cinematic=true;s.setSteeringTables(t);
  int group=-1,first=-1,second=-1,subject=-1;
  for(std::size_t i=0;i<program.objects.size()&&group<0;++i){int at=program.objects[i];if(mission_word(script,at+4)!=-1)continue;std::vector<int> ids;
   for(int k=0;k<mission_word(script,at+8);++k){int ptr=mission_word(script,at+12+k*4);int id=std::find(program.objects.begin(),program.objects.end(),ptr)-program.objects.begin();if(s.actors[id].actor_class==1||s.actors[id].actor_class==3)ids.push_back(id);}
   if(ids.size()>=2){group=i;first=ids[0];second=ids[1];}}
  for(auto&a:s.actors){a.active=false;bool member=false;if(group>=0){int at=program.objects[group];for(int k=0;k<mission_word(script,at+8);++k)member|=mission_word(script,at+12+4*k)==program.objects[a.id];}if(subject<0&&!member&&(a.actor_class==1||a.actor_class==3)&&a.steering.type>=0)subject=a.id;}
  if(group<0||subject<0)throw std::runtime_error("Missing aircraft fixture actors");
  auto&a=s.actors[subject];auto&c=a.steering;a.active=true;a.order=3;a.target=group;a.order_generation=7;
  c.active=true;c.motion=c.initial;c.motion.family=1;c.position={int(a.position.x),int(a.position.y),int(a.position.z)};c.last_clock=0;c.next_callback=1000;c.state=18;c.reference=-1;c.chosen=-1;c.generation=1;c.visible=true;
  c.orientation=steering::heading_matrix(t,0);
  // Targets remain ordinary active MOBs, but their own controllers are inert.
  s.actors[first].actor_class=0;s.actors[second].actor_class=0;
  auto tick=[&]{s.tick(.02,{},&world);};auto check=[&](bool ok,const char*msg){if(!ok)throw std::runtime_error(msg);};
  const unsigned seed=s.randomState();
  for(int field=1;field<=48;++field){if(field==20)s.actors[first].active=true;if(field==30){s.actors[first].active=false;s.actors[second].active=true;}tick();check(s.randomState()==seed&&c.generation==1&&c.chosen==-1&&c.state==18,"Pending group consumed before wake");}
  tick();check(c.chosen==second&&c.generation==7&&s.randomState()!=seed,"Wake did not use latest active group member");
  const int previous=c.chosen;const unsigned accepted=c.generation;
  c.next_callback=2000;a.order=4;a.target=first;++a.order_generation;
  while(s.source_clock()+21<1700){tick();check(c.chosen==previous&&c.generation==accepted,"Pending direct target applied early");}
  a.order=3;a.target=group;++a.order_generation;s.actors[second].active=false;s.actors[first].active=true;
  while(s.source_clock()<2000)tick();check(c.chosen==first&&c.generation==a.order_generation,"Superseding command did not win at wake");
  c.next_callback=2300;s.actors[first].active=false;++a.order_generation;
  while(s.source_clock()<2300)tick();check(c.chosen==-1,"Empty group selected an inactive actor");
  const int due=c.next_callback;s.actors[second].active=true;
  while(s.source_clock()<unsigned(due))tick();check(c.chosen==-1,"Failed command retried without a new order");
  ++a.order_generation;const int retry=c.next_callback;while(s.source_clock()<unsigned(retry))tick();check(c.chosen==second,"New order did not recover from an empty group");
  // Teleport remains an immediate script action, even with an AI wake far away.
  int waypoint=-1;for(std::size_t id=0;id<program.objects.size();++id)if(mission_word(script,program.objects[id]+4)==-2){waypoint=id;break;}
  if(waypoint<0)throw std::runtime_error("Missing teleport waypoint");
  auto put=[&](int at,int value){for(int k=0;k<4;++k)script.at(at+k)=unsigned(value)>>(k*8);};
  auto append=[&](std::vector<int> words){while(script.size()%4)script.push_back(0);int at=script.size();script.resize(at+words.size()*4);for(std::size_t k=0;k<words.size();++k)put(at+k*4,words[k]);return at;};
  int e1=mission_word(script,table+4),e2=mission_word(script,table+8),old=mission_word(script,e1+8);std::vector<int> refs;
  for(int k=0;k<script[e1+3];++k)refs.push_back(mission_word(script,old+k*4));refs.push_back(append({0,e2}));script[e1+3]=refs.size();put(e1+8,append(refs));
  script[e2+2]=1;script[e2+3]=1;put(e2+4,append({1,0}));int teleport=append({54,program.objects[subject],program.objects[waypoint]});put(e2+8,append({teleport}));
  Scenario warp(script,files.objectives,files.profiles,&world);warp.cinematic=true;warp.setSteeringTables(t);for(auto&x:warp.actors)x.active=false;
  auto& wa=warp.actors[subject];wa.active=true;wa.order=0;wa.target=-1;wa.steering.active=true;wa.steering.motion=wa.steering.initial;wa.steering.motion.velocity={};wa.steering.position={int(wa.position.x),int(wa.position.y),int(wa.position.z)};wa.steering.last_clock=0;wa.steering.next_callback=5000;
  for(int field=1;field<=49;++field)warp.tick(.02,{},&world);
  const auto dest=warp.actors[waypoint].spawn;
  check(wa.position.x==dest.x&&wa.position.y==dest.y&&wa.position.z==dest.z&&wa.steering.next_callback==5000,"Teleport waited for the aircraft callback");
  std::cout<<"PASS "<<(world.space?"orbital":"urban")<<" pending group/direct replacement, pre-wake activation, empty-group idle/new-order recovery, immediate Teleport49 through clock "<<s.source_clock()<<'\n';
 }
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
