#include "asteroid.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){if(argc!=2)return 2;auto t=load_steering_tables(argv[1]);unsigned seed,tint;int count,existing,now,scale;AsteroidPlayer p;steering::Vector pos;
while(std::cin>>seed>>count>>existing>>now>>scale>>tint){for(int&v:pos)std::cin>>v;for(int&v:p.drift)std::cin>>v;Asteroids a;for(int i=0;i<existing;++i){Asteroid q;q.fragment=true;q.next=INT32_MAX;q.position_clock=now;a.actors.push_back(q);}int spawned=a.spawn_scripted(t,p,seed,count,now,pos,tint,scale);std::cout<<spawned<<' '<<seed<<'\n';
for(int i=existing;i<int(a.actors.size());++i){const auto&q=a.actors[i];std::cout<<q.model<<' '<<q.half<<' '<<q.scale<<' '<<q.tint<<' '<<q.next<<' '<<q.health;for(auto v:q.position)std::cout<<' '<<v;for(auto v:q.velocity)std::cout<<' '<<v;for(auto v:q.basis)std::cout<<' '<<v;for(auto v:q.angle)std::cout<<' '<<v;for(auto v:q.spin)std::cout<<' '<<v;std::cout<<'\n';}
// Constructor time is later than the field clock: never integrate before birth.
a.step(t,p,seed,now+1000);for(int i=existing;i<int(a.actors.size());++i){const auto&q=a.actors[i];for(auto v:q.position)std::cout<<v<<' ';std::cout<<q.next<<'\n';}
// Retained visibility controls fragment expiry at its scheduled callback.
for(int i=existing;i<int(a.actors.size());++i)a.actors[i].visible=(i-existing)%2;
a.step(t,p,seed,now+2000);std::cout<<a.actors.size()-existing;for(int i=existing;i<int(a.actors.size());++i)std::cout<<' '<<a.actors[i].next;std::cout<<'\n';
}}
