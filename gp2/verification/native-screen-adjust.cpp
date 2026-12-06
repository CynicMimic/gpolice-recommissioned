// Private runtime viewport and mouse regression; real city plus original menu art.
#include "session.hpp"
#include <SDL.h>
#include <fstream>
#include <iostream>
using namespace woj::mission;
namespace fs=std::filesystem;
int main(int argc,char**argv)try {
 if(argc!=4)return 2;const fs::path assets=fs::absolute(argv[1]),out=fs::absolute(argv[2]);fs::create_directories(out);
 std::ifstream ini(argv[3]);std::string text((std::istreambuf_iterator<char>(ini)),{});auto parsed=woj::display::parse(text);if(!ini||!parsed.problems.empty())throw std::runtime_error("private config required");auto cfg=parsed.settings;
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());select_opengl_version(cfg.opengl_version);request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
 auto* window=SDL_CreateWindow("Private Screen Adjust",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!window||!SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());validate_opengl_context();
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);s.panel.screen=Screen::flight;s.panel.radio.clear();s.panel.tutorial.clear();
 Renderer renderer(window,world,assets/"hud.bin");renderer.set_presentation({true,true,true,80,true});renderer.set_graphics(cfg.antialiasing,cfg.filtering,view_range(cfg),cfg.haze,cfg.bloom,cfg.bloom_strength);renderer.set_shadows(cfg);
 for(bool menu:{false,true}) {
  if(menu){s.panel.frontend.emplace();auto& p=*s.panel.frontend;p.image=272;p.prompts=false;p.text.push_back({"Screen Adjust",180,24,true});p.boxes.push_back({200,120,112,24,true});p.hits.push_back({7,200,120,112,24});}
  for(auto offset:std::array<std::array<int,2>,4>{{{0,0},{10,10},{-10,-10},{99,99}}}) {
   renderer.set_screen_offset(offset[0],offset[1]);renderer.frame(s.scenario,s.flight,s.panel);const auto l=renderer.layout_for(false);const auto expected=screen_adjusted(widescreen_layout(1280,720),offset[0],offset[1]);
   if(!(l.frame==expected.frame)||!(l.scene==expected.scene)||!(l.output==expected.output))throw std::runtime_error("viewport mismatch");
   if(menu){const int x=int(l.frame.x+256.*l.frame.w/512),y=int(720-l.frame.y-l.frame.h+132.*l.frame.h/256);if(renderer.frontend_hit(*s.panel.frontend,x,y)!=7)throw std::runtime_error("shifted mouse target mismatch");if(renderer.frontend_hit(*s.panel.frontend,x+150,y)!=-1)throw std::runtime_error("outside mouse target mismatch");}
   renderer.capture(out/((menu?std::string("menu"):std::string("city"))+"-"+std::to_string(offset[0])+".ppm"));
   unsigned char pixel[3]{};glReadPixels(offset[0]>0?0:1279,offset[1]>0?719:0,1,1,GL_RGB,GL_UNSIGNED_BYTE,pixel);if(offset[0]&& (pixel[0]||pixel[1]||pixel[2]))throw std::runtime_error("exposed edge is not black");
   std::cout<<(menu?"menu":"city")<<' '<<offset[0]<<','<<offset[1]<<" passed\n";
  }
 }
 if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error");return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
