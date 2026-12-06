#include "../raptor_guns.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){if(argc!=2)return 2;auto t=load_steering_tables(argv[1]);RaptorMotion m;steering::Guns g;steering::Vector delta;int now,spent,visible;unsigned seed;
while(std::cin>>m.heading>>m.aim>>m.direction_mode>>g.ready_at>>g.next_mount>>g.profile>>g.skill>>g.mounts[0]>>g.mounts[1]>>g.mounts[2]>>delta[0]>>delta[1]>>delta[2]>>now>>spent>>seed>>visible){std::vector<steering::GunRequest> shots;auto mask=raptor_fire(t,m,g,delta,now,spent,seed,[&]{return bool(visible);},[&](const auto& shot){shots.push_back(shot);return true;});
std::cout<<mask<<' '<<m.heading<<' '<<m.aim<<' '<<m.direction_mode<<' '<<g.ready_at<<' '<<g.next_mount<<' '<<seed<<' '<<shots.size();for(const auto& shot:shots)std::cout<<' '<<shot.slot<<' '<<shot.descriptor;std::cout<<'\n';}}
