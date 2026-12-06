#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){
 SDL_Init(SDL_INIT_AUDIO);std::filesystem::path dir=argv[1];
 auto world=load_world(dir/"world.bin");MissionAudio audio(dir/"audio");Session s(world,dir,audio,false);
 struct Ungated{int clock,duration;};std::vector<Ungated> ungated;int first=0,contacts=0,visible_contacts=0;
 for(int f=1;f<=2040;++f){s.field(0);const int now=pal_clock(f);
  for(const auto& hit:s.scenario.impacts())if(hit.weapon==FlightWeapon::missile && !hit.expired){
   ++contacts;visible_contacts+=hit.presentation_visible;const int duration=hit.actor_id>=0?1200:1300;ungated.push_back({now,duration});
   std::cout<<"contact "<<now<<' '<<hit.actor_id<<' '<<hit.type<<' '<<hit.presentation_visible<<'\n';
  }
  ungated.erase(std::remove_if(ungated.begin(),ungated.end(),[&](const auto&v){return now-v.clock>=v.duration;}),ungated.end());
  if(now>=15000 && now<=29000)std::cout<<"occupancy "<<now<<' '<<s.panel.lights.size()<<' '<<ungated.size()<<' '<<s.panel.effects.size()<<'\n';
  if(f==790 || f==1038 || f==1539 || f==2039){std::cout<<"registry "<<f;for(auto id:s.scenario.targetRegistry())std::cout<<' '<<id;std::cout<<'\n';}
 }
 std::cout<<"totals "<<contacts<<' '<<visible_contacts<<'\n';
}
