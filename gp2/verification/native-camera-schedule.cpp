#include "camera_motion.hpp"
#include <iostream>
#include <string>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=2)return 2;const auto tables=load_steering_tables(argv[1]);CameraMotion state;
 steering::Vector drift{},target{};bool arrived=false;std::string kind;int cases=0;
 while(std::cin>>kind) {
  if(kind=="start") {int seq;steering::Vector p;std::cin>>seq;for(auto& x:p)std::cin>>x;for(auto& x:drift)std::cin>>x;state.start(p,0,drift);arrived=false;continue;}
  if(kind!="tick")return 2;
  int now,speed;unsigned generation;std::cin>>now>>generation>>speed;for(auto& x:target)std::cin>>x;
  advance_camera_motion(tables,state,now,generation,true,target,speed,true,drift,arrived);
  int expected;for(auto values:{state.position,state.fraction,state.velocity})for(int actual:values){std::cin>>expected;if(actual!=expected)throw std::runtime_error("Camera sequence field "+std::to_string(cases)+" value "+std::to_string(actual)+" != "+std::to_string(expected));}
  for(int actual:{state.last,state.next,int(state.stopped)}){std::cin>>expected;if(actual!=expected)throw std::runtime_error("Camera clock/state field "+std::to_string(cases)+" value "+std::to_string(actual)+" != "+std::to_string(expected));}
  ++cases;
 }
 std::cout<<"PASS "<<cases<<" original camera callback scheduling/integration samples\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
