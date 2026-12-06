#include "impact_effects.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){
 if(argc!=2)return 2;auto tables=load_steering_tables(argv[1]);
 int actor,player,type,target_player,space,budget;unsigned seed;
 while(std::cin>>actor>>player>>type>>target_player>>space>>budget>>seed){
  FlightImpact hit;hit.weapon=FlightWeapon::cannon;hit.actor_id=actor?4:-1;hit.type=type;
  steering::Vector normal{},drift{};
  std::cin>>hit.position.x>>hit.position.y>>hit.position.z;
  for(auto&v:normal)std::cin>>v;for(auto&v:drift)std::cin>>v;
  hit.normal={normal[0]/16384.,normal[1]/16384.,normal[2]/16384.};
  auto basis=cannon_contact_basis(tables,normal);
  std::vector<MeshEffect> effects(budget);for(auto&e:effects)e.budgeted=true;
  auto random=[&]{seed=seed*0x41c64e6du+0x3039u;return(seed>>16)&32767;};
  cannon_impact_effects(effects,hit,3000,player,basis,drift,target_player,random,space);
  const bool plasma=player && type==11;
  const size_t extra=budget+(plasma?0:2);
  std::cout<<seed<<' '<<effects.size()-extra;
  for(auto v:basis)std::cout<<' '<<v;
  if(!actor && !plasma){auto p=effects[budget].origin;std::cout<<' '<<int(p.x)<<' '<<int(p.y)<<' '<<int(p.z);}
  for(size_t i=extra;i<effects.size();++i){auto&e=effects[i];
   std::cout<<' '<<e.model<<' '<<int(e.origin.x)<<' '<<int(e.origin.y)<<' '<<int(e.origin.z);
   for(auto v:e.velocity)std::cout<<' '<<v;
   std::cout<<' '<<e.duration<<' '<<e.start_scale<<' '<<e.end_scale<<' '<<e.rotation<<' '<<e.angular_velocity
            <<' '<<e.gravity<<' '<<e.budgeted<<' '<<e.frames.size();
   for(auto v:e.frames)std::cout<<' '<<v;
   e.advance(3020);std::cout<<' '<<e.rotation;
  }
  std::cout<<'\n';
 }
}
