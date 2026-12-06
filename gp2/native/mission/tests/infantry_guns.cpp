#include "../steering_duel.hpp"
#include "../infantry.hpp"
#include <iostream>
#include <vector>
int main(int argc,char**argv) {
 if(argc!=2)return 2;auto t=woj::mission::load_steering_tables(argv[1]);
 using namespace woj::mission::steering;unsigned seed;Infantry infantry;int speed;
 while(std::cin>>infantry.recovery>>infantry.phase>>speed>>seed) {
  Vector p,target;int yaw,visible,spent,skill,ready,now;Guns guns;
  for(auto& x:p)std::cin>>x;std::cin>>yaw;for(auto& x:target)std::cin>>x;
  std::cin>>visible>>spent>>skill>>ready>>now>>guns.profile;
  for(int i=0;i<3;++i)std::cin>>guns.mounts[i];guns.skill=skill;guns.ready_at=ready;
  auto frame=heading_matrix(t,yaw);std::vector<int> emissions;
  auto fire=[&](const GunRequest& q) {
   auto shot=q;shot.skill=0;unsigned unused=0;
   woj::mission::SteeringTables::Mount mount;mount.orientation=heading_matrix(t,0);
   const auto round=muzzle_round(t,mount,shot,p,{},frame,target,unused);
   emissions.push_back(q.slot);emissions.push_back(q.descriptor);
   for(int x:round.origin)emissions.push_back(x);
   Vector delta;for(int i=0;i<3;++i)delta[i]=target[i]-round.origin[i];
   for(int x:normalized(t,delta))emissions.push_back(x);return true;
  };
  auto mask=road_fire(t,guns,p,frame,target,now,spent,seed,[&]{return bool(visible);},fire,&infantry,&yaw,&speed);
  std::cout<<mask<<' '<<guns.ready_at<<' '<<seed<<' '<<emissions.size()/8;
  for(int x:emissions)std::cout<<' '<<x;std::cout<<' '<<infantry.recovery<<' '<<infantry.phase<<' '<<speed<<' '<<yaw<<'\n';
 }
}
