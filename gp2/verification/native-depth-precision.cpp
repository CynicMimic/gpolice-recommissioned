// Controlled depth-separation regression and private city inspection cameras.
#include "session.hpp"
#include <SDL.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace woj::mission;
namespace fs=std::filesystem;
int main(int argc,char**argv)try {
 if(argc!=5)return 2;
 const fs::path assets=fs::absolute(argv[1]),out=fs::absolute(argv[2]),config=fs::absolute(argv[3]);fs::create_directories(out);
 std::ifstream ini(config);std::ostringstream text;text<<ini.rdbuf();auto parsed=woj::display::parse(text.str());if(!ini||!parsed.problems.empty())throw std::runtime_error("private config required");
 auto cfg=parsed.settings;cfg.view_depth=woj::display::ViewDepth::original;
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());select_opengl_version(cfg.opengl_version);request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
 auto* window=SDL_CreateWindow("Private depth verification",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 if(!window||!SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());validate_opengl_context();SDL_GL_SetSwapInterval(0);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 s.panel.screen=Screen::flight;s.panel.hud_hidden=true;s.panel.cockpit_hidden=true;s.panel.radio.clear();s.panel.tutorial.clear();
 const std::string mode=argv[4];const bool synthetic=mode=="planes";
 if(synthetic){
  for(auto& a:s.scenario.actors)a.active=false;
  auto& m=world.regions[0].geometry;m={};world.regions[0].force_field={};world.regions[0].gates.clear();
  auto quad=[&](float z,float r,float g){for(auto p:std::array<std::array<float,2>,6>{{{-20000,-15000},{20000,15000},{20000,-15000},{-20000,-15000},{-20000,15000},{20000,15000}}})m.vertices.push_back({p[0],p[1],z,0,0,r,g,0});};
  quad(80000,1,0);quad(79996,0,1);m.batches={{-1,0,12}};
  cfg.antialiasing=woj::display::AntiAliasing::off;cfg.bloom=false;cfg.shadows=0;cfg.haze=woj::display::Haze::off;
 }
 Renderer renderer(window,world,assets/"hud.bin");renderer.set_presentation({true,true,true,80,true});renderer.set_graphics(cfg.antialiasing,cfg.filtering,view_range(cfg),cfg.haze,cfg.bloom,cfg.bloom_strength);renderer.set_shadows(cfg);
 for(int i=0;i<12;++i){
  if(synthetic)s.panel.camera=SceneView{{0,0,double(i)*1.1},(i-5.5)*.002,0,0};
  else {Vec3 focus{6794098,0,2515038};Vec3 eye{focus.x+i*2,focus.y+5000,focus.z-100000};
   if(mode=="roof"){focus={6897664,89740.539,2506752};eye={focus.x+i*2,110000,focus.z-80000};}
   if(mode=="ruins"){focus={6529000,20000,2650000};eye={6571224.0+i*10,65000,2583815};}
   if(mode=="sign"){focus={6823645.96,64134,2670592};eye={6798645.96+(i-5.5)*10,72000,2670592+(i-5.5)*20};}
   if(mode=="facade"){focus={6438945,39620,1978883};eye={focus.x+i*2,focus.y+3000,focus.z+100000};}
   s.panel.camera=SceneView{eye,std::atan2(focus.x-eye.x,focus.z-eye.z),std::atan2(focus.y-eye.y,std::hypot(focus.x-eye.x,focus.z-eye.z)),mode=="sign"?.15:0};}
  renderer.frame(s.scenario,s.flight,s.panel);renderer.capture(out/((mode+"-")+std::to_string(i)+".ppm"));
  if(synthetic){unsigned red=0,green=0;std::vector<unsigned char> px(300*200*3);glReadPixels(490,260,300,200,GL_RGB,GL_UNSIGNED_BYTE,px.data());for(size_t k=0;k<px.size();k+=3){red+=px[k]>px[k+1]+10;green+=px[k+1]>px[k]+10;}std::cout<<i<<" red "<<red<<" green "<<green<<'\n';}
  SDL_GL_SwapWindow(window);
 }
 if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error");
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
