#include "session.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc<3)return 2;SDL_Init(SDL_INIT_AUDIO);auto assets=std::filesystem::path(argv[1]);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 std::vector<int> clocks;int mode=std::stoi(argv[2]);if(argc>3){std::ifstream in(argv[3]);for(int n;in>>n;)clocks.push_back(n);}
 auto&a=s.scenario.actors.at(10);const int native_wake=a.ground_wake_delay;
 if(mode==1 || mode==2)a.ground_wake_delay=18;
 if(mode==3)a.ground_command_clock=2000;
 std::size_t cursor=0;
 for(int field=0;field<110;++field) {
  if(mode==2 && cursor<clocks.size())a.ground_body_clock=clocks[cursor];
  s.field(0);
  if(mode==2)while(cursor<clocks.size()&&clocks[cursor]<=s.scenario.source_clock())++cursor;
  if(field==19) {
   const auto position=a.position;const int before=s.scenario.source_clock(),body=a.ground_body_clock,next=a.steering.next_callback;
   s.field(8);for(int p=0;p<25;++p)s.field(0);
   if(s.scenario.source_clock()!=before || a.position.x!=position.x || a.position.y!=position.y || a.position.z!=position.z || body!=a.ground_body_clock || next!=a.steering.next_callback)throw std::runtime_error("Pause advanced ground simulation");
   s.field(8);
  }
 }
 if(mode==3 && (a.ground_start_phase!=1 || a.steering.next_callback!=2556 || a.ground_motion.speed!=0))throw std::runtime_error("Late pending order skipped idle wake");
 std::cout<<"mode "<<mode<<" native_wake "<<native_wake<<" effective_wake "<<a.ground_wake_delay<<" clock "<<s.scenario.source_clock()<<" actor10 "<<int(a.position.x)<<' '<<int(a.position.y)<<' '<<int(a.position.z)<<" next "<<a.steering.next_callback<<" pause_pass\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
