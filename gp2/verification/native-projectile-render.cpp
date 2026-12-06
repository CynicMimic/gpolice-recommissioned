#include "session.hpp"
#include "projectile_visual.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private EPP trail check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 const auto assets=std::filesystem::path(argv[1]),output=std::filesystem::path(argv[2]);std::filesystem::create_directories(output);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 for(int n=0;n<700;++n)s.field(0);const auto view=s.scenario.scriptedView();
 if(!view){s.scenario.cinematic=true;s.flight.yaw=s.flight.pitch=s.flight.roll=0;}
 for(auto& a:s.scenario.actors)a.model=0;for(auto& r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}
 s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.radio.clear();s.panel.screen=Screen::flight;
 Renderer renderer(window,world,assets/"hud.bin");auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
 const auto b=view?view->basis:steering::Matrix{16384,0,0,0,16384,0,0,0,16384};auto eye=view?view->eye:s.flight.position;if(!view)eye.y+=646;const Vec3 p={eye.x+b[6]*18000./16384,eye.y+b[7]*18000./16384,eye.z+b[8]*18000./16384};
 auto changed=[](const auto& a,const auto& b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
 auto empty=frame();for(int warm=0;warm<4;++warm)empty=frame();
 if(!(world.models.at(5092).shape_flags&0x20) || (world.models.at(4977).shape_flags&0x20))throw std::runtime_error("Missing original SHP plane flags");
 for(auto test:std::vector<std::pair<FlightWeapon,int>>{{FlightWeapon::missile,1},{FlightWeapon::missile,5},{FlightWeapon::missile,10},{FlightWeapon::laser,10},{FlightWeapon::laser,12},{FlightWeapon::laser,16},{FlightWeapon::laser,24},{FlightWeapon::laser,21},{FlightWeapon::bomb,10},{FlightWeapon::bomb,11},{FlightWeapon::bomb,12}}) {
  auto visual=test.first==FlightWeapon::missile?missile_visual(test.second):test.first==FlightWeapon::bomb?bomb_visual(test.second):laser_visual(test.second,!world.sky.stars.empty());
  if(!visual.model || !world.models.count(visual.model)){std::cout<<"skipped_unavailable "<<int(test.first)<<' '<<test.second<<'\n';continue;}
  FlightProjectile shot;shot.weapon=test.first;shot.type=test.second;shot.position=p;shot.velocity={1000,2000,3000};shot.launch_pose={std::int16_t(-b[6]),std::int16_t(-b[7]),std::int16_t(-b[8]),b[3],b[4],b[5],b[0],b[1],b[2]};
  s.flight.projectiles={shot};auto visible=frame();const auto count=changed(visible,empty);
  if(count<10)throw std::runtime_error("Original projectile mesh invisible");
  const auto name=std::string(test.first==FlightWeapon::missile?"missile-":test.first==FlightWeapon::bomb?"bomb-":"laser-")+std::to_string(test.second);
  renderer.capture(output/(name+".ppm"));auto repeat=frame();
  if(repeat!=visible)throw std::runtime_error("Redrawing a frozen scene changed the pixels");
  s.flight.projectiles[0].velocity={-5000,2000,-1000};
  const auto velocity_pixels=changed(frame(),visible);
  if(velocity_pixels)throw std::runtime_error("Player projectile mesh ignores original launch basis");
  std::cout<<name<<" pixels "<<count<<" velocity_changes "<<velocity_pixels<<" repeat_background_changes "<<changed(repeat,visible)<<'\n';
 }
 for(int type:{7,11,17,18,19,20}) {
  auto shot=s.flight.projectiles.front();
  shot.weapon=FlightWeapon::cannon;shot.type=type;s.flight.projectiles.front()=shot;
  auto visible=frame();
  s.flight.projectiles.clear();auto background=frame();const auto count=changed(visible,background);
  const bool hidden=type==17 || type==18;
  if(hidden ? count!=0 : count<20)
      throw std::runtime_error("Incorrect player cannon drawable");
  s.flight.projectiles.push_back(shot);
  frame();renderer.capture(output/("cannon-"+std::to_string(type)+".ppm"));
  std::cout<<"cannon "<<type<<" pixels "<<count<<" hidden "<<hidden<<'\n';
 }
 for(int type:{1,3,5,6,7,9,10,11,12,13,14,15,16,17,18,19})for(int phase:{1,3}) {
  auto& shot=s.flight.projectiles[0];shot.weapon=FlightWeapon::missile;shot.type=type;shot.phase=phase;
  const auto halo=missile_halo(type,phase);auto enabled=frame();
  auto original=world.models.extract(halo.model);if(original.empty())throw std::runtime_error("Missing halo shape");
  auto body=frame();world.models.insert(std::move(original));const auto count=changed(enabled,body);
  if(count<1)throw std::runtime_error("Missile halo invisible");
  renderer.frame(s.scenario,s.flight,s.panel);renderer.capture(output/("halo-"+std::to_string(type)+"-phase"+std::to_string(phase)+".ppm"));
  std::cout<<"halo "<<type<<" phase "<<phase<<" pixels "<<count<<'\n';
 }
 for(int type:{1,2,5,6,7,9,10,11,12})for(int age:{0,100,800,1500}) {
  auto& shot=s.flight.projectiles[0];shot.weapon=FlightWeapon::bomb;shot.type=type;shot.age=age/1040.;
  if(!world.models.count(bomb_visual(type).model))continue;
  const auto halos=bomb_halos(type,age);auto enabled=frame();
  std::vector<decltype(world.models)::node_type> removed;
  for(const auto& halo:halos)if(halo.model){auto node=world.models.extract(halo.model);if(node.empty())throw std::runtime_error("Missing bomb halo shape");removed.push_back(std::move(node));}
  auto body=frame();for(auto& node:removed)world.models.insert(std::move(node));const auto count=changed(enabled,body);
  if(count<1)throw std::runtime_error("Bomb halo invisible");
  renderer.frame(s.scenario,s.flight,s.panel);renderer.capture(output/("bomb-halo-"+std::to_string(type)+"-age"+std::to_string(age)+".ppm"));
  std::cout<<"bomb_halo "<<type<<" age "<<age<<" pixels "<<count<<'\n';
 }
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
