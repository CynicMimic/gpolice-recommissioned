#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);auto* window=SDL_CreateWindow("Private dropship departure",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
 const std::filesystem::path assets=argv[1],out=argv[2];std::filesystem::create_directories(out);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 for(int f=0;f<2040;++f)s.field(0);
 for(int id:{34,35,36}){const auto&a=s.scenario.actors[id];if(a.order!=8 || a.presentation_model!=4260 || a.steering.motion.velocity[1]<=0)throw std::runtime_error("Dropship has not departed upward");std::cout<<id<<" pos "<<a.position.x<<' '<<a.position.y<<' '<<a.position.z<<" velocity "<<a.steering.motion.velocity[0]<<' '<<a.steering.motion.velocity[1]<<' '<<a.steering.motion.velocity[2]<<'\n';}
 const auto view=s.scenario.scriptedView();if(!view)throw std::runtime_error("No movie camera");
 for(auto&a:s.scenario.actors)a.model=0;for(auto&r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.radio.clear();
 auto& a=s.scenario.actors[34];a.model=4213;a.radius=10000;a.special_effects={};a.engine_light={};const auto& b=view->basis;const auto eye=view->eye;const int depth=30000;a.position={eye.x+b[6]*depth/16384.,eye.y+b[7]*depth/16384.,eye.z+b[8]*depth/16384.};a.steering.orientation=b;
 Renderer renderer(window,world,assets/"hud.bin");auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> p(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;};
 a.presentation_model=0;frame();const auto before=frame();renderer.capture(out/"arrival.ppm");a.presentation_model=4260;const auto after=frame();renderer.capture(out/"departure.ppm");const auto repeat=frame();int changed=0,repeated=0;for(std::size_t i=0;i<before.size();i+=3){changed+=before[i]!=after[i]||before[i+1]!=after[i+1]||before[i+2]!=after[i+2];repeated+=after[i]!=repeat[i]||after[i+1]!=repeat[i+1]||after[i+2]!=repeat[i+2];}if(changed<20 || repeated)throw std::runtime_error("Departure model rendering mismatch");std::cout<<"PASS Movie2 2040 neutral fields: three upward departures; model changed_pixels "<<changed<<" redraw_pixels "<<repeated<<'\n';return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
