// Private original preview comparison: actual menu SHPs, fixed retained angles.
#include "session.hpp"
#include <SDL.h>
#include <fstream>
#include <iostream>
using namespace woj::mission;
namespace fs=std::filesystem;
int main(int argc,char**argv)try {
 if(argc!=5 && argc!=6)return 2;const fs::path assets=fs::absolute(argv[1]),menus=fs::absolute(argv[2]),out=fs::absolute(argv[3]);fs::create_directories(out);
 std::ifstream ini(argv[4]);std::string text((std::istreambuf_iterator<char>(ini)),{});auto parsed=woj::display::parse(text);if(!ini||!parsed.problems.empty())throw std::runtime_error("private config required");auto cfg=parsed.settings;
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());select_opengl_version(cfg.opengl_version);request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
 auto* window=SDL_CreateWindow("Private original previews",0,0,1024,768,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!window||!SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());validate_opengl_context();
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);Renderer renderer(window,world,assets/"hud.bin");renderer.set_presentation({false,false,false,0,false});s.panel.frontend.emplace();auto& p=*s.panel.frontend;p.assets=menus;p.prompts=false;p.preview_group=275;
 for(bool briefing:{true,false})for(float angle:{0.f,90.f,float((briefing?0x308c:0x9ba0)*360./65536)}) {
  p.image=briefing?274:273;p.preview_model=briefing?278:280;p.preview_angle=angle;renderer.frame(s.scenario,s.flight,s.panel);renderer.capture(out/((briefing?std::string("craft"):std::string("weapon"))+"-"+std::to_string(int(angle))+".ppm"));
  if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error in preview");std::cout<<p.preview_model<<' '<<angle<<" passed\n";
 }
 if(argc==6){std::ifstream index(argv[5]);int group=0,model=0,count=0;while(index>>group>>model){const bool craft=model==278||model==409||model==651||model==782||model==953;p.preview_group=group;p.preview_model=model;p.preview_angle=90;p.image=craft?274:273;renderer.frame(s.scenario,s.flight,s.panel);if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error in preview catalogue");if(craft)renderer.capture(out/("craft-model-"+std::to_string(model)+".ppm"));++count;}if(count!=217)throw std::runtime_error("Incomplete original preview catalogue");std::cout<<"catalogue "<<count<<" passed\n";}
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
