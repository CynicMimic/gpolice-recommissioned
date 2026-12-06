#include "session.hpp"
#include "player_view.hpp"
#include "flight_geometry.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=3)return 2;
 SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private scripted asteroid check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 auto path=std::filesystem::path(argv[1]),out=std::filesystem::path(argv[2]);std::filesystem::create_directories(out);
 auto world=load_world(path/"world.bin");if(world.sky.stars.empty())throw std::runtime_error("Expected orbital Story27");
 MissionAudio audio(path/"audio");Session s(world,path,audio,true);
 s.field(1);s.field(0);
 auto step=[&]{if(s.panel.screen==Screen::training){s.field(0);s.field(1);}s.field(0);};
 for(int n=0;n<120;++n)step();
 if(s.scenario.actors.size()<=55 || !s.scenario.actors[5].scripted_asteroid() || s.scenario.actors[55].steering.type!=263)throw std::runtime_error("Expected Story27 authored asteroid actors5/55");
 auto& a=s.scenario.actors[5];for(auto& other:s.scenario.actors)if(other.id!=5)other.model=0;
 const auto view=scene_view(s.flight,s.panel.external,s.scenario.scriptedView());
 auto tables=load_steering_tables(path/"steering.bin");const double angles=65536./6.283185307179586;
 const auto basis=steering::body_matrix(tables,std::lround(-view.roll*angles),std::lround(-view.pitch*angles),std::lround(view.yaw*angles));
 a.active=true;a.destroyed=false;a.hull=a.max_hull;a.position={view.eye.x+basis[6]*45000./16384,view.eye.y+basis[7]*45000./16384,view.eye.z+basis[8]*45000./16384};
 a.steering.position={int(a.position.x),int(a.position.y),int(a.position.z)};a.steering.fraction={};a.steering.motion.velocity={};a.velocity={};a.steering.orientation=basis;
 if(!a.asteroid_tint || a.drawable_scale<220 || a.drawable_scale>251)throw std::runtime_error("Missing authored asteroid scale/tint initialization");
 Renderer renderer(window,world,path/"hud.bin");
 auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> p(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;};
 auto difference=[](const auto& x,const auto& y){unsigned n=0;for(size_t i=0;i<x.size();i+=3)n+=x[i]!=y[i]||x[i+1]!=y[i+1]||x[i+2]!=y[i+2];return n;};
 auto parent=frame();renderer.capture(out/"parent.ppm");const auto tint=a.asteroid_tint;const auto scale=a.drawable_scale;
 a.drawable_scale=scale*2;auto large=frame();a.drawable_scale=scale;a.asteroid_tint=0xffff;auto pale=frame();a.asteroid_tint=tint;
 const auto scale_pixels=difference(parent,large),tint_pixels=difference(parent,pale);
 if(scale_pixels<10 || tint_pixels<10)throw std::runtime_error("Parent scale/tint does not affect rendered pixels");
 s.panel.effects.clear();s.panel.fragments.clear();s.panel.lights.clear();s.scenario.damage(5,a.max_hull+1000,s.scenario.player_id);
 int dispatch_field=-1;for(int n=0;n<100;++n){step();if(!s.panel.effects.empty()){dispatch_field=n;break;}}
 if(dispatch_field<0)throw std::runtime_error("Scripted asteroid damage did not dispatch burst");
 unsigned peak=0;int captures=0;
 for(int n=0;n<45;++n){if(n==0 || n==5 || n==15 || n==35){auto effects=s.panel.effects;s.panel.effects.clear();auto empty=frame();s.panel.effects=effects;auto full=frame();auto pixels=difference(empty,full);peak=std::max(peak,pixels);if(pixels>0)++captures;
  renderer.capture(out/("burst-"+std::to_string(n)+".ppm"));if(frame()!=full)throw std::runtime_error("Repeated rendering changed burst");
  std::cout<<"burst "<<n<<" effects "<<effects.size()<<" changed_pixels "<<pixels<<'\n';
  if(n==5){s.field(8);const auto before=s.panel.elapsed_fields;auto paused=frame();for(int k=0;k<4;++k)s.field(0);if(s.panel.elapsed_fields!=before || frame()!=paused)throw std::runtime_error("Pause advanced burst");s.field(8);s.field(0);}
 }step();}
 if(peak<20 || captures<2)throw std::runtime_error("Special burst not visibly rendered");
 s.field(8);s.field(0,true);if(!s.panel.effects.empty() || !s.panel.fragments.empty() || !s.panel.lights.empty())throw std::runtime_error("Reset retained burst");
 std::cout<<"parent actor5 scale "<<scale<<" tint "<<tint<<" scale_pixels "<<scale_pixels<<" tint_pixels "<<tint_pixels<<" dispatch_field "<<dispatch_field<<" peak_burst_pixels "<<peak<<" pause_redraw_reset passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
