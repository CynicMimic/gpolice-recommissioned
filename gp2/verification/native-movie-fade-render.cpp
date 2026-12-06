#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);auto* window=SDL_CreateWindow("Private movie fade",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
 const std::filesystem::path assets=argv[1],out=argv[2];std::filesystem::create_directories(out);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);Renderer renderer(window,world,assets/"hud.bin");
 for(int f=0;f<2050;++f)s.field(0);if(s.scenario.result!=MissionResult::flying || s.scenario.cinematic_end_clock<0)throw std::runtime_error("Movie tail not live at field2050");
 auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> p(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;};
 s.scenario.cinematic_fade_clock=-1;frame();const auto base=frame();renderer.capture(out/"base.ppm");
 for(int age:{0,1,750,1500,2250,2999}) {
  s.scenario.cinematic_fade_clock=int(s.scenario.source_clock())-age;const auto pixels=frame();renderer.capture(out/(std::to_string(age)+".ppm"));const auto repeat=frame();int max_error=0,changed=0,repeated=0;const int fade=movie_fade_intensity(s.scenario.source_clock(),s.scenario.cinematic_fade_clock);
  for(std::size_t i=0;i<base.size();++i){max_error=std::max(max_error,std::abs(int(pixels[i])-std::max(0,int(base[i])-fade)));changed+=pixels[i]!=base[i];repeated+=pixels[i]!=repeat[i];}
  if(max_error>1 || repeated || (age>1 && !changed))throw std::runtime_error("Subtractive fade or repeat mismatch");
  std::cout<<"age "<<age<<" intensity "<<fade<<" changed_channels "<<changed<<" max_subtraction_error "<<max_error<<" redraw_channels "<<repeated<<'\n';
 }
 std::cout<<"PASS bounded movie tail subtractive render\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
