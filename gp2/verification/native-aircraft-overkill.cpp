// Damage delivery and AI callback boundaries; fixtures use the actual Patrol profile.
#include "session.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
namespace fs=std::filesystem;
static void require(bool yes,const char* why){if(!yes)throw std::runtime_error(why);}
int main(int argc,char**argv)try {
 if(argc!=2 && argc!=4)return 2;
 const fs::path assets=fs::absolute(argv[1]);
 auto data=load_world(assets/"world.bin");auto files=load_mission_files(assets);auto script=files.script;
 for(int i=1,n=mission_half(script,4),table=mission_word(script,16);i<n;++i){int at=mission_word(script,table+4*i);script[at+2]=script[at+3]=0;}
 auto math=load_steering_tables(assets/"steering.bin");FlightWorld world;world.retail=&data.collision;world.math_tables=&math;world.ground_height=[&](double x,double z){return data.regions[0].ground_at(x,z);};for(auto&r:data.regions)world.dome_domains.push_back(r.domain);
 auto fixture=[&](int role,int health,int stage=1) {
  Scenario s(script,files.objectives,files.profiles,&world);s.setSteeringTables(math);for(auto&a:s.actors)a.active=false;
  auto&a=s.actors.at(27);require(a.name=="MURDERER FTR" && a.max_hull==1500,"Expected actual Patrol Murderer profile");
  a.active=true;a.destroyed=false;a.hull=a.epp_resistance=health;a.lethal_stage=health<=0?stage:0;a.order=health<=0?13:0;a.target=-1;
  a.position.y=100000;auto&c=a.steering;c.active=true;c.initial.family=role==15?1:3;c.motion=c.initial;c.motion.velocity={};c.position={int(a.position.x),100000,int(a.position.z)};c.last_clock=0;c.next_callback=100;c.visible=true;c.state=health<=0?27:9;c.crash.active=health<=0 && stage==3;c.crash.gravity=false;
  return s;
 };
 if(argc==4) {
  // Native rendered proof: a real authored fighter at a controlled open-air
  // pose receives one Seeker hit while already lethally damaged. This is
  // a fixture, not a reenactment of the player's missing input journal.
  const fs::path out=fs::absolute(argv[2]),config=fs::absolute(argv[3]);fs::create_directories(out);
  std::ifstream ini(config);std::string text((std::istreambuf_iterator<char>(ini)),{});auto parsed=woj::display::parse(text);require(ini.good()||ini.eof(),"private config required");require(parsed.problems.empty(),"invalid private config");
  auto cfg=parsed.settings;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);select_opengl_version(cfg.opengl_version);request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
  auto* window=SDL_CreateWindow("Private aircraft overkill",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);require(window&&SDL_GL_CreateContext(window),SDL_GetError());validate_opengl_context();SDL_GL_SetSwapInterval(0);
  MissionAudio audio(assets/"audio");audio.silence();Session game(data,assets,audio,false);game.panel.screen=Screen::flight;game.panel.radio.clear();game.panel.tutorial.clear();game.panel.hud_hidden=true;game.panel.cockpit_hidden=true;
  for(auto&a:game.scenario.actors)a.active=false;
  auto&a=game.scenario.actors.at(27);a.active=true;a.hull=-1;a.lethal_stage=3;a.order=13;a.position={6833503,70000,2505463};a.velocity={};
  auto&c=a.steering;c.active=true;c.motion=c.initial;c.motion.velocity={};c.position={int(a.position.x),int(a.position.y),int(a.position.z)};c.last_clock=0;c.next_callback=10000;c.state=27;c.crash.active=true;c.crash.gravity=false;c.orientation=steering::heading_matrix(math,32768);
  game.panel.camera=SceneView{{a.position.x,a.position.y+1000,a.position.z-18000},0,-.055,0};game.flight.position={a.position.x,a.position.y+1000,a.position.z-18000};game.flight.velocity={};
  Renderer renderer(window,data,assets/"hud.bin");renderer.set_presentation({true,true,true,80,true});renderer.set_graphics(cfg.antialiasing,cfg.filtering,view_range(cfg),cfg.haze,cfg.bloom,cfg.bloom_strength);renderer.set_shadows(cfg);
  renderer.frame(game.scenario,game.flight,game.panel);renderer.capture(out/"before-hit.ppm");
  game.scenario.damage(27,900,game.scenario.player_id);std::cout<<"after Seeker active "<<a.active<<" destroyed "<<a.destroyed<<" hull "<<a.hull<<" stage "<<a.lethal_stage<<'\n';
  game.field(0);renderer.frame(game.scenario,game.flight,game.panel);renderer.capture(out/"after-hit.ppm");
  require(glGetError()==GL_NO_ERROR,"GL error");return 0;
 }
 int role,kind,difficulty,health,amount,expected,ended,cases=0;
 while(std::cin>>role>>kind>>difficulty>>health>>amount>>expected>>ended) {
  auto s=fixture(role,health);auto&a=s.actors.at(27);s.damage(27,player_weapon_damage(amount,false,difficulty),s.player_id);
  require(a.destroyed==bool(ended)&&a.active==!bool(ended),"Original overkill branch mismatch");require(a.hull==(ended?0:expected),"Original signed damage remainder mismatch");
  require(s.enemy_kills==unsigned(health>0 && expected<=0),"Kill score must be counted once at lethal hit");
  if(expected<=0){const auto kills=s.enemy_kills;s.damage(27,1000,s.player_id);require(s.enemy_kills==kills,"Overkill counted a second kill");}
  ++cases;
 }
 require(cases>0,"Original rows required");
 for(int stage:{1,2,3}) {
  auto s=fixture(15,-1,stage);auto&a=s.actors.at(27);s.damage(27,399,s.player_id);require(a.active&&a.hull==-400,"Exact -400 prematurely broke up");s.damage(27,1,s.player_id);require(!a.active&&a.destroyed,"-401 did not break up");
 }
 {auto s=fixture(15,-1,3);auto&a=s.actors.at(27);s.damage(27,300,s.player_id);for(int i=0;i<4;++i)s.tick(.02,{},&world);require(a.hull==-301,"Wreck hull reset before AI deadline");s.tick(.02,{},&world);require(a.hull==-1&&a.steering.next_callback==150,"Visible death callback did not reset/rearm at100");s.damage(27,399,s.player_id);s.tick(.02,{},&world);s.tick(.02,{},&world);require(a.active&&a.hull==-400,"Damage did not persist between AI callbacks");s.damage(27,1,s.player_id);require(a.destroyed,"Inter-callback overkill did not finish wreck");}
 {auto s=fixture(15,-1,3);auto&a=s.actors.at(27);a.steering.visible=false;s.damage(27,100,s.player_id);for(int i=0;i<5;++i)s.tick(.02,{},&world);require(a.hull==-1&&a.steering.next_callback==350,"Offscreen death callback must retain250-clock cadence");}
 std::cout<<"PASS "<<cases<<" original damage cases; pending/initializing/falling -400/-401, single-score, retained100/150/350 deadlines\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
