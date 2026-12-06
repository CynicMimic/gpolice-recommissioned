#include "session.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try{
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);auto* window=SDL_CreateWindow("Private aircraft breakup check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 auto path=std::filesystem::path(argv[1]),out=std::filesystem::path(argv[2]);std::filesystem::create_directories(out);auto world=load_world(path/"world.bin");MissionAudio audio(path/"audio");Session s(world,path,audio,false);Renderer renderer(window,world,path/"hud.bin");
 auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> p(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;};
 int checks=0;for(int f=1;f<=1300;++f){s.field(0);if(f!=1020 && f!=1080 && f!=1160 && f!=1210)continue;
  auto fragments=s.panel.fragments;s.panel.fragments.clear();auto empty=frame();s.panel.fragments=fragments;auto full=frame();unsigned changed=0;for(size_t i=0;i<full.size();i+=3)changed+=full[i]!=empty[i]||full[i+1]!=empty[i+1]||full[i+2]!=empty[i+2];
  renderer.capture(out/(std::to_string(f)+".ppm"));int primary=0;for(const auto&v:fragments)primary+=v.primary;
  auto lights=s.panel.lights;s.panel.lights.clear();auto dark=frame();s.panel.lights=lights;unsigned lit=0;for(size_t i=0;i<full.size();i+=3)lit+=full[i]!=dark[i]||full[i+1]!=dark[i+1]||full[i+2]!=dark[i+2];
  if(changed>=10)++checks;std::cout<<"field "<<f<<" primary "<<primary<<" polygons "<<fragments.size()-primary<<" fragment_pixels "<<changed<<" lit_pixels "<<lit<<" lights "<<lights.size()<<'\n';
 }if(checks<2)throw std::runtime_error("Ordinary aircraft debris was not visibly rendered at two checkpoints");return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
