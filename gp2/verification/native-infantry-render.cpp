#include "session.hpp"
#include <iostream>
#include <set>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private infantry pose check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 const auto assets=std::filesystem::path(argv[1]),output=std::filesystem::path(argv[2]);std::filesystem::create_directories(output);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 for(int n=0;n<700;++n)s.field(0);const auto view=s.scenario.scriptedView();if(!view)throw std::runtime_error("requires scripted movie camera");
 for(auto& a:s.scenario.actors)a.model=0;for(auto& r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}
 s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.radio.clear();s.panel.screen=Screen::flight;
 Renderer renderer(window,world,assets/"hud.bin");auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
 auto changed=[](const auto& a,const auto& b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
 auto empty=frame();for(int warm=0;warm<4;++warm)empty=frame();
 s.scenario.actors.emplace_back();auto& actor=s.scenario.actors.back();actor.id=int(s.scenario.actors.size())-1;actor.actor_class=4;actor.active=true;actor.model=3933;actor.steering.active=true;
 const auto b=view->basis;auto eye=view->eye;actor.position={eye.x+b[6]*12000./16384,eye.y+b[7]*12000./16384,eye.z+b[8]*12000./16384};actor.steering.orientation={std::int16_t(-b[0]),std::int16_t(-b[1]),std::int16_t(-b[2]),b[3],b[4],b[5],std::int16_t(-b[6]),std::int16_t(-b[7]),std::int16_t(-b[8])};
 std::set<std::vector<unsigned char>> poses;
 for(int phase:{0,1,2,3,4,5,7}) {
  actor.infantry.phase=phase;auto shown=frame();unsigned count=changed(shown,empty);if(count<20)throw std::runtime_error("infantry pose invisible");
  renderer.capture(output/("light-phase"+std::to_string(phase)+".ppm"));
  s.flight.yaw+=1;s.flight.pitch+=.5;s.flight.roll+=1;if(frame()!=shown)throw std::runtime_error("infantry mesh depends on unrelated player attitude");
  poses.insert(shown);std::cout<<"phase "<<phase<<" model "<<actor.infantry.model(actor.model)<<" pixels "<<count<<'\n';
 }
 if(poses.size()!=7)throw std::runtime_error("source infantry mesh phases collapsed");
 std::cout<<"distinct_poses 7 repeated_frame_stable 1 attitude_changes 0\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
