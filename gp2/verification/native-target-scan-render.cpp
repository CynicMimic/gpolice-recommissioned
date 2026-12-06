#include "session.hpp"
#include "hud-presentation.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try{
 const auto presentation = fixture_hud_presentation(argc, argv);
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);auto* window=SDL_CreateWindow("Private scan HUD",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
 const std::filesystem::path assets=argv[1],out=argv[2];std::filesystem::create_directories(out);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);Renderer renderer(window,world,assets/"hud.bin");
 renderer.set_presentation(presentation);
 const bool space=!world.sky.stars.empty();
 const Vec3 player=s.flight.position;const double yaw=s.flight.yaw;const int id=8;
 auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
 auto changed=[](const auto&a,const auto&b){int n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
 for(bool unknown:{false,true}) {
  s.panel.screen=Screen::pause;s.field(0,true);s.panel.screen=Screen::flight;s.scenario.cinematic=false;int complete=-1,first_lock=-1;
  for(int field=1;field<=260;++field) {
   for(auto& a:s.scenario.actors)a.active=false;s.scenario.civilians.slots.clear();s.flight.position=player;s.flight.velocity={};s.flight.yaw=yaw;s.flight.pitch=s.flight.roll=0;
   auto& a=s.scenario.actors[id];a.active=true;a.destroyed=false;a.actor_class=6;a.radius=1000;a.collision_half={1000,1000,1000};a.collision_class=0x4000000;a.model=5017;a.requires_scan=unknown;a.max_hull=100;a.hull=field<130?100:80;a.epp_resistance=a.hull;a.name="SCAN FIXTURE";a.side=2;a.position=player;const auto nose=s.flight.forward();a.position.x+=nose.x*30000;a.position.z+=nose.z*30000;a.position.y+=646;
   s.panel.screen=Screen::flight;s.field(0);s.panel.screen=Screen::flight;s.panel.radio.clear();
   if(s.flight.aimed_actor==id && first_lock<0)first_lock=field;if(a.identified && complete<0)complete=field;
   if(!unknown && a.identified)throw std::runtime_error("Known target incorrectly triggers mission Identified");
   if(unknown && !space && a.identified && pal_clock(field)-pal_clock(first_lock-1)<=5000)throw std::runtime_error("Scan completes before strict5000clock boundary");
   if(field==1 || field==30 || field==120 || field==130 || field==136 || field==143 || field==240 || field==241 || field==250) {
    frame();const auto before=frame();const auto scan=s.panel.target_scan;const auto hit=s.panel.target_hit;const auto acquisition=s.flight.acquisition;
    renderer.capture(out/(std::string(unknown?"unknown-":"known-")+std::to_string(field)+".ppm"));const int repeat=changed(before,frame());if(repeat>16)throw std::runtime_error("Redraw changes scan state/image");
    if(scan.remaining!=s.panel.target_scan.remaining || hit.clock!=s.panel.target_hit.clock || acquisition.lock_age!=s.flight.acquisition.lock_age)throw std::runtime_error("Rendering changes HUD simulation");
    std::cout<<unknown<<" field "<<field<<" clock "<<pal_clock(field)<<" tracked "<<s.panel.tracked<<" remaining "<<scan.remaining<<" identified "<<a.identified<<" hit_age "<<hit.age(pal_clock(field))<<" repeated_pixels "<<repeat<<'\n';
   }
  }
  if(first_lock<0 || (unknown && complete<0))throw std::runtime_error("No acquisition or identification");
  std::cout<<"unknown "<<unknown<<" first_lock "<<first_lock<<" identification "<<complete<<'\n';
 }
 std::cout<<"PASS bounded "<<(space?"orbital":"urban")<<" native scan/hit state and redraw checks\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
