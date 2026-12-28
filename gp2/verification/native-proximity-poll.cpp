#include "mission_files.hpp"
#include <algorithm>
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=2)return 2;auto files=load_mission_files(argv[1]);
 for(int mode:{0,1,2}) {
  const bool movie=mode==1,custom=mode==2;
  Scenario::Bytes script(4096);auto w=[&](int at,int v){for(int k=0;k<4;++k)script.at(at+k)=unsigned(v)>>(8*k);};constexpr int objects=32,events=800,table=936;auto obj=[](int id){return objects+80*id;};script[0]=5;script[4]=8;w(8,objects);w(12,table);w(16,table);
  for(int i=0;i<5;++i){int at=obj(i);w(at,i==4?0:obj(i+1));w(at+4,i>=2?-2:i);if(i>=2){w(at+12,100000);w(at+16,10000);w(at+20,100000);}else{script[at+9]=i?0:1;w(at+12,3038);w(at+28,100000);w(at+32,10000);w(at+36,100000);w(at+64,0);}}
  int cursor=1000;auto event=[&](int index,int test,const std::vector<int>& params,const std::vector<std::vector<int>>& actions){int at=events+16*index;w(table+index*4,at);script[at]=index;script[at+2]=test;script[at+3]=actions.size();w(at+4,cursor);for(int v:params){w(cursor,v);cursor+=4;}w(at+8,cursor);int refs=cursor;cursor+=actions.size()*4;for(std::size_t i=0;i<actions.size();++i){w(refs+4*i,cursor);for(int v:actions[i]){w(cursor,v);cursor+=4;}}};
  event(0,0,{},{{5,obj(0)}});event(1,0,{},{{5,obj(1)},{0,events+48},{0,events+64},{0,events+80},{0,events+96}});event(2,4,{obj(0),obj(3),0,0,0},{{0,events+112}});event(3,5,{obj(1),obj(4),10,10,10},{});event(4,1,{1,0},{});event(5,6,{obj(1),0},{});event(6,0,{},{});event(7,1,{1,0},{});
  // Cinematics arm slot 2 explicitly. Real missions use the resident handoff.
  if(movie)event(6,0,{},{{0,events+32}});
  Scenario s(script,files.objectives,files.profiles,nullptr,false,nullptr,1,false,custom?0:-1,false,movie);
  auto fired=[&](int id){return std::find(s.fired.begin(),s.fired.end(),id)!=s.fired.end();};if(!fired(6))throw std::runtime_error("Immediate event delayed");s.identify(1);int within=0,outside=0,timer=0,identified=0,nested=0;
  for(int field=1;field<=80;++field){if(field==26)s.actors[1].position.x+=1000;if(field==(custom?12:24)){s.tick(0,{100000,10000,100000});if(fired(2))throw std::runtime_error("Zero-time tick polls proximity");}s.tick(.02,{100000,10000,100000});if(!within&&fired(2))within=field;if(!outside&&fired(3))outside=field;if(!timer&&fired(4))timer=field;if(!identified&&fired(5))identified=field;if(!nested&&fired(7))nested=field;}
  if(within!=(custom?13:25) || outside!=(custom?37:49) || timer!=49 || identified!=1 || nested!=(custom?61:73))
      throw std::runtime_error("Proximity/timer/immediate cadence disagreement");
  std::cout<<"PASS "<<(custom?"custom":movie?"movie":"gameplay")<<" Within "<<within
           <<" Outside "<<outside<<" Timer "<<timer<<" NestedTimer "<<nested<<" Identified "<<identified<<'\n';
 }
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
