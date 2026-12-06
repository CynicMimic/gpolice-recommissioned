// Original-descriptor differential and private rendered civilian death fixtures.
#include "session.hpp"
#ifndef CIVILIAN_BASELINE
#include "civilian_effects.hpp"
#endif
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
namespace fs=std::filesystem;
static void require(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
int main(int argc,char**argv)try {
 if(argc!=3 && argc!=4)return 2;
 const auto assets=fs::absolute(argv[1]);auto math=load_steering_tables(assets/"steering.bin");
#ifndef CIVILIAN_BASELINE
 if(std::string(argv[2])=="--descriptors") {
  int mode,visible,bypass,blast;unsigned seed;steering::Vector blast_origin{};
  while(std::cin>>mode>>seed>>visible>>bypass>>blast>>blast_origin[0]>>blast_origin[1]>>blast_origin[2]) {
   std::vector<MeshEffect> effects;Fragment wreck;bool has_wreck=false;
   if(visible || bypass) {
    if(mode==0)civilian_burst_layers(effects,{100000,12000,200000},{511,-301,1001},10000,seed);
    else {civilian_ground_layers(effects,{100000,12000,200000},10000,seed);wreck=civilian_wreck(math,1574,{100000,12000,200000},{511,-301,1001},0,10000,seed,blast,blast_origin);has_wreck=true;}
   }
   std::cout<<seed<<' '<<effects.size()+has_wreck<<'\n';
   auto vec=[](const auto& v){for(auto n:v)std::cout<<' '<<int(n);};
   for(const auto& e:effects) {
    std::cout<<e.model<<' '<<(e.frames.empty()?1:e.frames.size())<<' '<<e.duration<<' '<<e.delay<<' '<<e.start_scale<<' '<<e.end_scale<<' '<<e.budgeted;
    vec(std::array<int,3>{int(e.origin.x),int(e.origin.y),int(e.origin.z)});vec(e.velocity);vec(e.basis);std::cout<<'\n';
   }
   if(has_wreck) {
    std::cout<<wreck.model<<" 1 "<<wreck.deadline-10000<<" 0 256 256 0";vec(wreck.position);vec(wreck.velocity);vec(wreck.basis);std::cout<<'\n';
    vec(wreck.spin.rates);std::cout<<'\n';
   }
  }
  return 0;
 }
#endif
 require(argc==4,"private config argument required");const fs::path out=fs::absolute(argv[2]),config=fs::absolute(argv[3]);fs::create_directories(out);
 std::ifstream ini(config);std::string text((std::istreambuf_iterator<char>(ini)),{});auto parsed=woj::display::parse(text);require(ini.good()||ini.eof(),"private config unreadable");require(parsed.problems.empty(),"private config invalid");auto cfg=parsed.settings;
 SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);select_opengl_version(cfg.opengl_version);request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
 auto* window=SDL_CreateWindow("Private civilian destruction",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);require(window&&SDL_GL_CreateContext(window),SDL_GetError());validate_opengl_context();SDL_GL_SetSwapInterval(0);
 auto data=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");audio.silence();Renderer renderer(window,data,assets/"hud.bin");
 renderer.set_presentation({true,true,true,80,true});renderer.set_graphics(cfg.antialiasing,cfg.filtering,view_range(cfg),cfg.haze,cfg.bloom,cfg.bloom_strength);renderer.set_shadows(cfg);
 for(int test=0;test<8;++test) {
  const bool air=test==1,missile=test==2,hidden=test==3,side=test==4,projectile=test==7;
  const int blast=test==5?600:test==6?5000:0;
  Session game(data,assets,audio,false);game.panel.screen=Screen::flight;game.panel.radio.clear();game.panel.tutorial.clear();game.panel.hud_hidden=true;game.panel.cockpit_hidden=true;
  for(auto& a:game.scenario.actors)a.active=false;
  for(auto& s:game.scenario.civilians.slots){s.road={};s.wake=1000000;}
  game.scenario.civilians.population={0,0};auto& car=game.scenario.civilians.slots.at(0);car.row=air?10:0;car.model=game.scenario.civilians.profiles[car.row].model;car.flying=air;car.hull=100;
  car.road.active=true;car.road.position={6833503,70000,2505463};car.road.endpoint=car.road.position;car.road.velocity={};car.road.yaw=32768;car.road.previous_clock=0;
  game.scenario.civilians.population[int(air)]=1;
  const Vec3 eye={6833503,71000,2487463};game.panel.camera=SceneView{eye,0,-.055,0};game.flight.position=eye;game.flight.velocity={};game.flight.yaw=0;game.flight.pitch=-.055;
  if(hidden){car.road.position[2]=2469463;car.road.endpoint=car.road.position;}
  if(side){car.road.position[0]+=37000;car.road.position[2]=int(eye.z)+40000;car.road.endpoint=car.road.position;game.set_presentation_extent(4./3.);}
  const auto prefix=std::string(projectile?"projectile":blast==600?"blast":blast==5000?"large-blast":side?"side":air?"air":missile?"missile":hidden?"hidden":"ground");
  // One neutral field establishes the ordinary prior-view classifier.
  game.field(0);renderer.frame(game.scenario,game.flight,game.panel);renderer.capture(out/(prefix+"-before.ppm"));
  const int id=AmbientTraffic::first_id;
#ifndef CIVILIAN_BASELINE
  if(projectile) {
   FlightProjectile shot{FlightWeapon::cannon,{double(car.road.position[0]),double(car.road.position[1]),double(car.road.position[2]-1000)},{0,0,30000},1.,id};shot.damage=102;shot.actor_half=1;shot.wall_half=1;game.flight.projectiles.push_back(shot);
   game.field(0);require(!car.road.active,"Actual cannon contact failed to retire civilian");
  } else {
  game.scenario.damageCivilian(id,100,true,missile?FlightWeapon::seeker:FlightWeapon::cannon);
  require(car.road.active && car.hull==0,"Exact zero must stay alive");require(game.scenario.takeCivilianDestruction().empty(),"Nonlethal hit emitted destruction");
  game.scenario.damageCivilian(id,2,true,(missile||blast)?FlightWeapon::seeker:FlightWeapon::cannon,blast,{double(car.road.position[0]+100),double(car.road.position[1]-100),double(car.road.position[2]-100)});
  }
#else
  game.scenario.damageCivilian(id,100,true);game.scenario.damageCivilian(id,2,true);
#endif
  require(!car.road.active && game.scenario.civilian_kills==1,"Lethal hit did not retire/count once");const auto random=game.scenario.randomState();const int wake=car.wake;
  game.scenario.damageCivilian(id,500,true);require(game.scenario.civilian_kills==1 && game.scenario.randomState()==random && car.wake==wake,"Duplicate death changed traffic state");
  const unsigned effect_random=game.panel.effect_random;
  for(int field=1;field<=600;++field) {
   game.field(0);
   if(field==1 || field==6 || field==16 || field==36 || field==100 || field==300 || field==600) {
    renderer.frame(game.scenario,game.flight,game.panel);renderer.capture(out/(prefix+"-"+std::to_string(field)+".ppm"));
    std::cout<<prefix<<' '<<field<<" effects "<<game.panel.effects.size()<<" fragments "<<game.panel.fragments.size()<<" shake "<<game.panel.camera_shake.amplitude<<" flash "<<game.panel.destruction_flash.start<<'\n';
   }
#ifndef CIVILIAN_BASELINE
   if(field==1) {
    require(game.scenario.takeCivilianDestruction().empty(),"Event not consumed once");
    require((hidden||side)?game.panel.effects.empty():!game.panel.effects.empty(),"Death visibility mismatch");
    if(side)require(!game.panel.wide_effects.empty() && game.panel.effect_random==effect_random,"Side effects altered original RNG or were omitted");
    require(game.panel.destruction_flash.start<0,"Civilian must not use aircraft white flash");
    if(missile)require(game.panel.fragments.size()==1 && game.panel.fragments[0].whole,"Missing original thrown car shell");
   }
#endif
  }
  require(game.panel.effects.empty() && game.panel.fragments.empty() && game.panel.wide_effects.empty() && game.panel.wide_fragments.empty(),"Destruction did not expire");
  require(glGetError()==GL_NO_ERROR,"GL error");
 }
 std::cout<<"PASS civilian lifecycle and render checks\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
