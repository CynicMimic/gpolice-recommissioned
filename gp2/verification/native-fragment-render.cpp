#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try{
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);auto* window=SDL_CreateWindow("Private fragment check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 const auto assets=std::filesystem::path(argv[1]),out=std::filesystem::path(argv[2]);std::filesystem::create_directories(out);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 for(int i=0;i<700;++i)s.field(0);const auto view=s.scenario.scriptedView();if(!view)throw std::runtime_error("Expected movie view");
 for(auto&a:s.scenario.actors){if(a.steering.type==132)std::cout<<"orion_actor "<<a.id<<" model "<<a.model<<" tree "<<a.shape_tree<<" hierarchy "<<a.hierarchy<<'\n';a.model=0;}for(auto&r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}s.scenario.civilians.slots.clear();
 s.panel.effects.clear();s.panel.fragments.clear();s.panel.explosions.clear();s.panel.radio.clear();s.flight.projectiles.clear();
 auto& actor=s.scenario.actors.at(1);actor.model=7228;actor.shape_tree=0;actor.hierarchy=0;actor.position={view->eye.x+view->basis[6]*65000./16384,view->eye.y+view->basis[7]*65000./16384,view->eye.z+view->basis[8]*65000./16384};actor.steering.type=132;actor.steering.initial.family=0;actor.steering.orientation={16384,0,0,0,16384,0,0,0,16384};actor.steering.motion.velocity={};actor.radius=3500;actor.active=false;actor.destroyed=false;actor.death_until=0;
 s.field(0);s.panel.effects.clear();actor.destroyed=true;s.field(0);actor.model=0;
 if(s.panel.fragments.size()!=5)throw std::runtime_error("Expected five authored Orion chunks, got "+std::to_string(s.panel.fragments.size()));
 Renderer renderer(window,world,assets/"hud.bin");auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> p(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;};
 auto check=[&](const char* name){auto saved=s.panel.fragments;s.panel.fragments.clear();auto empty=frame();s.panel.fragments=saved;auto full=frame();unsigned changed=0;for(size_t i=0;i<full.size();i+=3)changed+=full[i]!=empty[i]||full[i+1]!=empty[i+1]||full[i+2]!=empty[i+2];if(changed<10)throw std::runtime_error("Invisible fragments");renderer.capture(out/(std::string(name)+".ppm"));
 if(!s.panel.lights.empty()) {auto lights=s.panel.lights;s.panel.lights.clear();auto dark=frame();s.panel.lights=lights;unsigned lit=0;for(size_t i=0;i<full.size();i+=3)lit+=full[i]!=dark[i]||full[i+1]!=dark[i+1]||full[i+2]!=dark[i+2];if(!lit)throw std::runtime_error("Fragment light has no visible effect");std::cout<<name<<" lit_pixels "<<lit<<'\n';}
 std::cout<<name<<" count "<<saved.size()<<" pixels "<<changed<<'\n';};
 if(s.panel.destruction_flash.intensity(pal_clock(s.panel.elapsed_fields))!=255)throw std::runtime_error("Orion final entry missed its white flash");
 std::cout<<"orion_final_flash 255 shake_strength "<<s.panel.camera_shake.amplitude<<'\n';
 s.panel.destruction_flash={};
 s.panel.effects.clear();check("launch");
 for(int n=0;n<10;++n)s.field(0);s.panel.effects.clear();check("spinning");
 bool split=false;unsigned maximum=0;unsigned lights=0;int split_field=-1;
 for(int n=0;n<260;++n){
  std::vector<int> deadlines;for(const auto& f:s.panel.fragments)if(f.primary && f.deadline<=int(pal_clock(s.panel.elapsed_fields+1)))deadlines.push_back(f.deadline);
  s.field(0);
  for(int deadline:deadlines){unsigned found=0;for(const auto& light:s.panel.lights)found+=light.start==unsigned(deadline)&&light.duration==1200;if(!found)throw std::runtime_error("Missing fragment expiry light");++lights;}
  unsigned secondary=0;for(auto&f:s.panel.fragments)secondary+=!f.primary;maximum=std::max(maximum,secondary);
  unsigned occupied=secondary;for(const auto&e:s.panel.effects)occupied+=e.budgeted;if(occupied>35)throw std::runtime_error("Shared debris/particle budget exceeded35");if(!split&&secondary){s.panel.effects.clear();check("split");split=true;split_field=n;}
  if(split_field>=0&&n==split_field+12){s.panel.effects.clear();check("spread");}
 }
 if(maximum>35)throw std::runtime_error("Polygon admission exceeded35");
 if(!split||!s.panel.fragments.empty())throw std::runtime_error("Missing breakup or expiry");
 if(lights!=5)throw std::runtime_error("Expected five timed fragment lights");
 std::cout<<"expiry_lights "<<lights<<'\n';
 std::cout<<"maximum_polygons "<<maximum<<" final_fragments "<<s.panel.fragments.size()<<'\n';
 const auto end_view=s.scenario.scriptedView();if(!end_view)throw std::runtime_error("Expected final camera");
 actor.model=7228;actor.shape_tree=0;actor.hierarchy=0;actor.position={end_view->eye.x-end_view->basis[6]*300000./16384,end_view->eye.y-end_view->basis[7]*300000./16384,end_view->eye.z-end_view->basis[8]*300000./16384};
 actor.destroyed=false;s.field(0);s.panel.effects.clear();s.panel.lights.clear();s.panel.camera_shake={};s.panel.destruction_flash={};actor.destroyed=true;s.field(0);
 if(!s.panel.fragments.empty()||!s.panel.effects.empty())throw std::runtime_error("Offscreen Orion created destruction visuals");
 if(s.panel.camera_shake.active||s.panel.destruction_flash.start>=0)throw std::runtime_error("Hidden final destruction created camera feedback");
 std::cout<<"hidden_final_visuals 0 hidden_feedback 0\n";
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
