#include "session.hpp"
#include "effect_visibility.hpp"
#include "player_view.hpp"
#include "flight_geometry.hpp"
#include <iostream>
#include <set>
using namespace woj::mission;
int main(int argc,char**argv){SDL_Init(SDL_INIT_AUDIO);auto path=std::filesystem::path(argv[1]);auto world=load_world(path/"world.bin");MissionAudio audio(path/"audio");Session s(world,path,audio,false);auto tables=load_steering_tables(path/"steering.bin");std::vector<bool> dead(s.scenario.actors.size());int total_chunks=0,expiry=0;
for(int f=1;f<=2040;++f){const auto view=s.scenario.scriptedView();const auto camera=scene_view(s.flight,s.panel.external,view,s.panel.camera_shake.yaw,s.panel.camera_shake.pitch);const double angle=65536./6.283185307179586;const auto basis=view?view->basis:steering::body_matrix(tables,std::lround(-camera.roll*angle),std::lround(-camera.pitch*angle),std::lround(camera.yaw*angle));auto visible=effect_view(flight_math::fixed(camera.eye),basis,!world.sky.stars.empty());std::vector<bool> prior;for(const auto&a:s.scenario.actors){auto radius=world.model_radii.find(a.model);prior.push_back(visible.visible(flight_math::fixed(a.position),radius==world.model_radii.end()?0:radius->second));}
std::set<std::tuple<int,int,int>> old;for(const auto&v:s.panel.fragments)old.emplace(v.model,v.key,v.deadline);int due=0;for(const auto&v:s.panel.fragments)due+=v.primary&&v.deadline<=int(pal_clock(f));expiry+=due;s.field(0);const int now=pal_clock(f);int born=0;for(const auto&v:s.panel.fragments)born+=v.primary&&!old.count({v.model,v.key,v.deadline});total_chunks+=born;
for(const auto&a:s.scenario.actors){bool finished=a.destroyed&&(!a.active||!a.death_until);if(finished&&!dead[a.id])std::cout<<"death "<<now<<' '<<a.id<<' '<<a.model<<' '<<aircraft_role(a,s.scenario.player_id)<<' '<<prior[a.id]<<' '<<born<<'\n';dead[a.id]=finished;}
if(born)std::cout<<"born "<<now<<' '<<born<<'\n';if(due)std::cout<<"expiry "<<now<<' '<<due<<'\n';if(now>=15000&&now<=29000)std::cout<<"occupancy "<<now<<' '<<s.panel.lights.size()<<" 0 "<<s.panel.effects.size()<<'\n';}
std::cout<<"totals "<<total_chunks<<' '<<expiry<<'\n';}
