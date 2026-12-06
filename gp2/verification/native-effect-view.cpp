#include "session.hpp"
#include <iostream>
#include <vector>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=2)return 2;
 SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* w=SDL_CreateWindow("Private effect check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 auto ctx=SDL_GL_CreateContext(w);
 auto world=load_world(std::filesystem::path(argv[1])/"world.bin");
 MissionAudio audio(std::filesystem::path(argv[1])/"audio");
 Session s(world,argv[1],audio,false);
 for(int i=0;i<500;++i)s.field(0);
 auto view=s.scenario.scriptedView();
 if(!view)throw std::runtime_error("Expected a scripted camera");
 // Freeze the world; only change the irrelevant player attitude. Exclude all
 // actors, panels and scenery so the changed pixels belong to the effect.
 for(auto& a:s.scenario.actors)a.model=0;
 s.scenario.civilians.slots.clear();
 for(auto& r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}
 s.panel.radio.clear();s.panel.screen=Screen::flight;s.scenario.cinematic=true;
 Renderer render(w,world,std::filesystem::path(argv[1])/"hud.bin");
 auto b=view->basis;Vec3 center=view->eye;
 center.x+=b[6]*5000./16384;center.y+=b[7]*5000./16384;center.z+=b[8]*5000./16384;
 auto pixels=[&]{std::vector<unsigned char> p(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;};
 render.frame(s.scenario,s.flight,s.panel);auto empty=pixels();
 s.panel.explosions.push_back({center,1100,s.panel.elapsed_fields});
 render.frame(s.scenario,s.flight,s.panel);auto first=pixels();
 s.flight.yaw+=1.5707963267948966;s.flight.pitch+=.8;s.flight.roll+=1;
 render.frame(s.scenario,s.flight,s.panel);auto second=pixels();
 size_t lit=0,changed=0;
 for(size_t i=0;i<first.size();i+=3){lit+=first[i]!=empty[i]||first[i+1]!=empty[i+1]||first[i+2]!=empty[i+2];changed+=first[i]!=second[i]||first[i+1]!=second[i+1]||first[i+2]!=second[i+2];}
 std::cout<<"visible_effect_pixels "<<lit<<" attitude_dependent_pixels "<<changed<<"\n";
 if(lit<100||changed)throw std::runtime_error("Scripted camera billboard regression");
 return 0;
} catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}
