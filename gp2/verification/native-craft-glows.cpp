#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=3)return 2;
 SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private engine glow check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 auto context=SDL_GL_CreateContext(window);
 auto assets=std::filesystem::path(argv[1]);auto world=load_world(assets/"world.bin");
 MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 for(int n=0;n<500;++n)s.field(0);
 for(auto& a:s.scenario.actors)if(a.id!=45)a.model=0;
 for(auto& region:world.regions){region.geometry={};region.force_field={};region.replacements.clear();}
 s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.radio.clear();
 if(s.scenario.actors[45].model!=4213 || !s.panel.craft_glow_scales.count(45))throw std::runtime_error("Expected movie7 dropship fixture");
 const auto scales=s.panel.craft_glow_scales.at(45);
 for(int i=0;i<4;++i)if(scales[i]<206 || scales[i]>=300)throw std::runtime_error("Original dropship flicker bounds changed");
 Renderer renderer(window,world,assets/"hud.bin");
 auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> bytes(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,bytes.data());return bytes;};
 auto first=frame();renderer.capture(argv[2]);
 s.flight.yaw+=1;s.flight.pitch+=.5;s.flight.roll+=1;
 if(first!=frame())throw std::runtime_error("Engine glow depends on unrelated player attitude");
 s.panel.craft_glow_scales.clear();auto off=frame();unsigned changed=0;
 for(std::size_t i=0;i<first.size();i+=3)changed+=first[i]!=off[i]||first[i+1]!=off[i+1]||first[i+2]!=off[i+2];
 if(changed<1000)throw std::runtime_error("Engine glow is invisible");
 std::cout<<"engine_glow_slots 4 visible_pixels "<<changed<<" attitude_changes 0 fixed_frame_stable 1\n";
 // Move only the previous drawable position. The actor controller may move
 // it again in field(), after the presentation visibility sample.
 auto& actor=s.scenario.actors.at(45);
 s.panel.craft_glow_scales[45]=scales;
 for(bool shown:{false,true,false,true}) {
  const auto view=s.scenario.scriptedView().value();const int z=shown?30000:-200000;
  actor.position={view.eye.x+view.basis[6]*double(z)/16384,
                  view.eye.y+view.basis[7]*double(z)/16384,
                  view.eye.z+view.basis[8]*double(z)/16384};
  const auto before=s.panel.craft_glow_scales.at(45);s.field(0);
  if((s.panel.craft_glow_scales.at(45)!=before)!=shown)throw std::runtime_error("Wrong parent visibility for craft glow");
 }
 std::cout<<"Four previous-field parent visibility transitions passed\n";return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
