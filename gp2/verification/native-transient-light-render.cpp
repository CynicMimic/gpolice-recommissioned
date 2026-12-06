#include "session.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc<3 || argc>4)return 2;const bool real_city=argc==4;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private transient lighting",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 auto assets=std::filesystem::path(argv[1]),out=std::filesystem::path(argv[2]);std::filesystem::create_directories(out);
 auto world=load_world(assets/"world.bin");const bool orbital=!world.sky.stars.empty();if(orbital&&!real_city){world.sky.regions.clear();world.sky.far_background={};world.sky.near_background={};}MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);s.field(0);
 for(auto&a:s.scenario.actors){a.model=0;a.engine_light={};}s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.fragments.clear();s.panel.radio.clear();s.panel.screen=Screen::flight;
 s.scenario.returnPlayerView();s.panel.external=false;s.flight.yaw=s.flight.pitch=s.flight.roll=0;if(!real_city)for(auto&r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}
 WorldMesh quad;for(auto xy:std::vector<std::array<float,2>>{{-6000,-4000},{6000,4000},{6000,-4000},{-6000,-4000},{-6000,4000},{6000,4000}}){quad.vertices.push_back({xy[0],xy[1],0,0,0,.35f,.35f,.35f});quad.normals.push_back({0,0,-16384,1});}quad.batches.push_back({-1,0,6});quad.face_flags={0,0};world.models[999999]=quad;
 MissionActor actor;actor.id=s.scenario.actors.size();actor.model=999999;actor.active=true;actor.actor_class=5;actor.position=s.flight.position;actor.position.y+=646;actor.position.z+=16000;s.scenario.actors.push_back(actor);
 for(bool city:real_city?std::vector<bool>{true}:std::vector<bool>{false,true}) {
 if(city) {
  s.scenario.actors.back().model=0;
  if(!real_city && orbital) {
   auto variant=quad;variant.prelit_shades.assign(6,30);for(auto& v:variant.vertices){v.r*=30.f/128;v.g*=30.f/128;v.b*=30.f/128;}
   world.sky.lit_models={variant};SpacePart part{actor.position,{16384,0,0,0,16384,0,0,0,16384},{{999999,20000000,0}}};world.sky.regions={{actor.position,100000,{{part}}}};
  }
  if(!real_city && !orbital)for(auto& region:world.regions) {
   region.geometry=quad;region.geometry.baked_light=true;
   for(auto& v:region.geometry.vertices){v.x+=actor.position.x;v.y+=actor.position.y;v.z+=actor.position.z;v.r*=101.f/128;v.g*=101.f/128;v.b*=101.f/128;}
   region.geometry.light_groups={{{int(actor.position.x),int(actor.position.y),int(actor.position.z)},0,6}};
  }
  if(real_city && orbital) {
   SpacePart chosen{};double smallest=1e30;
   for(const auto& region:world.sky.regions)for(const auto& compound:region.compounds)for(const auto& part:compound) {
    if(part.lods.empty())continue;const auto& mesh=world.sky.lit_models.at(part.lods[0].variant);
    double radius=0;for(const auto&v:mesh.vertices)radius=std::max(radius,std::max({std::abs(double(v.x)),std::abs(double(v.y)),std::abs(double(v.z))}));
    if(radius>1000 && radius<smallest && !mesh.normals.empty()){smallest=radius;chosen=part;}
   }
   if(smallest==1e30)throw std::runtime_error("No original orbital mesh fixture");
   actor.position=s.flight.position;actor.position.y+=646;actor.position.z+=4*smallest;
   chosen.position=actor.position;chosen.lods.resize(1);chosen.lods[0].threshold=20000000;
   world.sky.regions={{actor.position,int(2*smallest),{{chosen}}}};
   std::cout<<"original orbital model "<<chosen.lods[0].model<<" variant "<<chosen.lods[0].variant<<" radius "<<smallest<<'\n';
  }
  if(real_city && !orbital && world.regions.at(s.panel.world_region).geometry.light_groups.empty())throw std::runtime_error("Real city has no imported light groups");
 }
 Renderer renderer(window,world,assets/"hud.bin");auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char>p(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;};
 auto compare=[&](const auto&a,const auto&b){int maximum=0,changed=0,darker=0;long sum=0;for(int y=160;y<320;++y)for(int x=220;x<420;++x){int d=0;for(int k=0;k<3;++k){int v=int(b[(y*640+x)*3+k])-a[(y*640+x)*3+k];maximum=std::max(maximum,std::abs(v));sum+=v;darker+=v<0;d|=v;}changed+=d!=0;}return std::array<long,4>{maximum,changed,darker,sum};};
 for(bool cinematic:{false,true}) {
  s.scenario.cinematic=cinematic;const_cast<ScriptLighting&>(s.scenario.lighting())=ScriptLighting{};s.panel.lights.clear();const auto baseline=frame();
  renderer.capture(out/(std::string(city?"city-":"actor-")+(cinematic?"cinematic-baseline.ppm":"ordinary-baseline.ppm")));
  TransientLight light{actor.position,pal_clock(s.panel.elapsed_fields),1300};light.position.z-=1000;s.panel.lights={light};const auto positive=frame();const auto strong=compare(baseline,positive);
  if(positive!=frame())throw std::runtime_error("Redraw changed light output");renderer.capture(out/(std::string(city?"city-":"actor-")+(cinematic?"cinematic-positive.ppm":"ordinary-positive.ppm")));
  s.panel.lights.push_back(light);const auto doubled=compare(baseline,frame());
  if(!real_city && (city||orbital) && doubled[3]<=strong[3])throw std::runtime_error("City did not use both light slots");
  if(!real_city && !city && !orbital && frame()!=positive)throw std::runtime_error("Model consumed extra city light slot");
  s.panel.lights.resize(1);
  s.panel.lights[0].position.z=actor.position.z-(orbital?520000:130000);const auto weak=compare(baseline,frame());
  s.panel.lights[0].position.z=actor.position.z-(orbital?2000000:300000);if(frame()!=baseline)throw std::runtime_error("Distant light changed renderer");
  s.panel.lights[0]=light;s.panel.lights[0].start=pal_clock(s.panel.elapsed_fields)-1300;if(frame()!=baseline)throw std::runtime_error("Expired light changed renderer");
  std::cout<<(orbital?"orbital ":"urban ")<<(city?"static ":"actor ")<<(cinematic?"cinematic":"ordinary")<<" strong max/pixels/darker/sum";for(auto v:strong)std::cout<<' '<<v;std::cout<<" two_light_sum "<<doubled[3]<<" weak";for(auto v:weak)std::cout<<' '<<v;std::cout<<" distant_expired_redraw_equal\n";
  if(strong[1]<100 || strong[0]<5)throw std::runtime_error("Positive light invisible");
  if(!real_city && !cinematic && (weak[0]>2 || weak[2]))throw std::runtime_error("Weak light replaced ordinary baseline lighting");
 }
 }
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
