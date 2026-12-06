#include "../vehicle_raptor_npc.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
 if(argc!=2)return 2;auto t=load_steering_tables(argv[1]);RaptorMotion m;RaptorNavigation n;int reset;
 while(std::cin>>reset) {
  if(reset){m={};m.npc=true;m.rendered_pose={m.standing_positions(t),m.standing_rotations(t)};}
  std::cin>>m.clock>>m.mode>>m.forward>>m.side>>m.speed>>m.side_mode>>m.movement_direction>>m.gait_scale>>m.forward_command>>m.npc_period;
  m.contact=1;n.animation_flags(m);m.advance_model_gait(t);
  std::cout<<m.gait_flags<<' '<<m.mode<<' '<<m.leg_height;
  for(const auto& v:{m.stride,m.root})for(int x:v)std::cout<<' '<<x;
  auto pose=m.npc_pose(t);
  for(unsigned name:{0x10063,0x10064,0x10068,0x10069,0x1006a,0x1006d,0x1006b,0x1006c,0x1006e,0x1006f}) {
   for(int x:pose.positions.at(name))std::cout<<' '<<x;for(int x:pose.rotations.at(name))std::cout<<' '<<x;
  }
  std::cout<<'\n';
 }
}
