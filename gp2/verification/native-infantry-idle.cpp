#include "session.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=2)return 2;
 SDL_Init(SDL_INIT_AUDIO);
 auto root=std::filesystem::path(argv[1]);auto w=load_world(root/"world.bin");MissionAudio audio(root/"audio");Session s(w,root,audio,false);
 auto require=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
 int states=0,body_steps=0;bool descending=false;
 for(int field=1;field<=1083;++field) {
  auto previous=s.scenario.actors;s.field(0);
  for(int id=60;id<=63;++id) {
   const auto& a=s.scenario.actors.at(id);if(!a.active || !a.ground_motion_active)continue;
   require(a.model==3933&&a.order==0&&!a.ground_mode,"Requires ordinary PAL Movie2 idle infantry");
   require(a.ground_spawn_ready&&!a.ground_spawn_road,"Infantry constructor not registered");
   require(a.ground_start_phase==0,"Idle infantry entered movement callback");
   require((a.steering.next_callback-a.ground_spawn_clock-a.ground_wake_delay)%1000==0,"Idle callback stopped using 1000-clock period");
   require(a.ground_body_clock==int(pal_clock(a.ground_body_field))&&!(a.ground_body_field&1),"Infantry attachment lost shared body phase");
   require(a.position.x==a.spawn.x&&a.position.z==a.spawn.z,"Idle infantry wandered horizontally");
   if(previous[id].active&&previous[id].ground_body_clock!=a.ground_body_clock)++body_steps;
   descending|=a.velocity.y<0;++states;
  }
 }
 require(states>1000&&body_steps>500&&descending,"Insufficient real idle/body activity");
 for(int id=60;id<=63;++id){const auto&a=s.scenario.actors[id];std::cout<<id<<" position "<<a.position.x<<' '<<a.position.y<<' '<<a.position.z<<" wake "<<a.ground_wake_delay<<" next "<<a.steering.next_callback<<'\n';}
 std::cout<<"PASS "<<states<<" ordinary Movie2 idle states; "<<body_steps<<" body updates; no 60-clock motion callbacks or horizontal wandering\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
