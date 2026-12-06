// Private disc-derived city views: real placements, fixed camera, no gameplay mutation.
#include "session.hpp"
#include <SDL.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace woj::mission;
namespace fs=std::filesystem;
int main(int argc,char**argv)try {
 if(argc!=4 && argc!=5)return 2;
 const fs::path assets=fs::absolute(argv[1]),out=fs::absolute(argv[2]),config=fs::absolute(argv[3]);fs::create_directories(out);
 std::ifstream ini(config);std::ostringstream text;text<<ini.rdbuf();auto parsed=woj::display::parse(text.str());if(!ini||!parsed.problems.empty())throw std::runtime_error("private config required");
 auto cfg=parsed.settings;cfg.view_depth=woj::display::ViewDepth::original;
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());select_opengl_version(cfg.opengl_version);request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
 auto* window=SDL_CreateWindow("Private city transparency",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 if(!window||!SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());validate_opengl_context();SDL_GL_SetSwapInterval(0);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 s.panel.screen=Screen::flight;s.panel.hud_hidden=true;s.panel.cockpit_hidden=true;s.panel.radio.clear();s.panel.tutorial.clear();

#ifdef WOJ_TEST_BLEND_MODES
 if(argc==5 && std::string(argv[4])=="synthetic") {
  for(auto& a:s.scenario.actors)a.active=false;
  s.panel.camera=SceneView{{0,0,-5000},0,0,0};s.panel.world_region=0;
  for(unsigned mode=0;mode<4;++mode) {
   auto& mesh=world.regions[0].geometry;mesh={};
   auto vertex=[](float x,float y,float z,float r,float g,float b){return WorldVertex{x,y,z,0,0,r/255,g/255,b/255};};
   auto quad=[&](float z,float r,float g,float b){for(auto p:std::array<std::array<float,2>,6>{{{-10000,-10000},{10000,10000},{10000,-10000},{-10000,-10000},{-10000,10000},{10000,10000}}})mesh.vertices.push_back(vertex(p[0],p[1],z,r,g,b));};
   quad(1000,64,128,192);quad(0,64,32,16);mesh.batches={{-1,0,6},{65000,6,6}};mesh.face_flags={0,0,0x100,0x100};
   const CollisionData::PlacementKey glass{0,99};
   world.regions[0].placed_ranges={{glass,6,6}};
   world.textures[65000]={1,1,{255,255,255,255}};world.texture_blends[65000]=mode;
   Renderer renderer(window,world,assets/"hud.bin");renderer.set_presentation({true,true,false,80,false});
   renderer.set_graphics(woj::display::AntiAliasing::off,woj::display::TextureFiltering::nearest,view_range(cfg),woj::display::Haze::off,false,0);
   auto no_shadows=cfg;no_shadows.shadows=0;renderer.set_shadows(no_shadows);renderer.frame(s.scenario,s.flight,s.panel);
   renderer.capture(out/("blend-"+std::to_string(mode)+".ppm"));
   unsigned char pixel[3]{};glReadPixels(640,360,1,1,GL_RGB,GL_UNSIGNED_BYTE,pixel);
   const int expected[4][3]={{64,80,104},{128,160,208},{0,96,176},{80,136,196}};
   for(int k=0;k<3;++k)if(std::abs(int(pixel[k])-expected[mode][k])>1)throw std::runtime_error("incorrect blend pixel mode "+std::to_string(mode)+": "+std::to_string(pixel[0])+","+std::to_string(pixel[1])+","+std::to_string(pixel[2]));
   std::cout<<"blend "<<mode<<" pixel "<<int(pixel[0])<<' '<<int(pixel[1])<<' '<<int(pixel[2])<<" passed\n";
   if(!s.panel.collision)throw std::runtime_error("private city session has no collision state");
   s.panel.collision->removed_placements[0].insert(glass);
   renderer.frame(s.scenario,s.flight,s.panel);
   glReadPixels(640,360,1,1,GL_RGB,GL_UNSIGNED_BYTE,pixel);
   const int opaque[]={64,128,192};
   for(int k=0;k<3;++k)if(std::abs(int(pixel[k])-opaque[k])>1)
       throw std::runtime_error("removed translucent city range remained visible");
   s.panel.collision->removed_placements[0].erase(glass);
  }
  return 0;
 }
#endif
 Renderer renderer(window,world,assets/"hud.bin");renderer.set_presentation({true,true,true,80,true});renderer.set_graphics(cfg.antialiasing,cfg.filtering,view_range(cfg),cfg.haze,cfg.bloom,cfg.bloom_strength);renderer.set_shadows(cfg);
 struct View {const char* name;Vec3 focus;Vec3 offset;};
 const View views[]={
  {"lamp",{6833503,2168+9000,2505463},{16000,7000,18000}},
  {"billboard",{6820861,22969,2558809},{0,1000,-15000}},
  {"billboard-side",{6815576,72505,2587372},{-15000,1000,0}},
  {"street",{6360159,2168+8000,2793873},{20000,5000,20000}},
  {"light-panels",{6282984,69029,2893450},{-15000,3000,15000}}
 };
 const bool moving=argc==5 && std::string(argv[4])=="motion";
 for(const auto& v:views){
  if(moving && std::string(v.name)!="lamp" && std::string(v.name)!="billboard")continue;
  const Vec3 eye{v.focus.x+v.offset.x,v.focus.y+v.offset.y,v.focus.z+v.offset.z};s.panel.camera=SceneView{eye,std::atan2(v.focus.x-eye.x,v.focus.z-eye.z),std::atan2(v.focus.y-eye.y,std::hypot(v.focus.x-eye.x,v.focus.z-eye.z)),0};
  // Radial view depth should follow this private inspection camera.

  for(int i=0;i<(moving?16:3);++i){
   if(moving){const double a=(i-7.5)*.012;const Vec3 offset{v.offset.x*std::cos(a)+v.offset.z*std::sin(a),v.offset.y+std::sin(i*.45)*800,-v.offset.x*std::sin(a)+v.offset.z*std::cos(a)};const Vec3 eye{v.focus.x+offset.x,v.focus.y+offset.y,v.focus.z+offset.z};s.panel.camera=SceneView{eye,std::atan2(-offset.x,-offset.z),std::atan2(-offset.y,std::hypot(offset.x,offset.z)),0};s.panel.elapsed_fields=unsigned(i*4);}
   renderer.frame(s.scenario,s.flight,s.panel);renderer.capture(out/(std::string(v.name)+"-"+std::to_string(i)+".ppm"));SDL_GL_SwapWindow(window);
  }
 }
 if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error in city fixture");
 for(size_t i=0;i<world.regions.size();++i){size_t count=0;for(auto f:world.regions[i].geometry.face_flags)count+=bool(f&0x100);std::cout<<"region "<<i<<" translucent triangles "<<count<<'\n';}
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
