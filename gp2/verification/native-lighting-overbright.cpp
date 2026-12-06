#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=2)return 2;
 SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private texture modulation check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 auto context=SDL_GL_CreateContext(window);
 auto assets=std::filesystem::path(argv[1]);auto world=load_world(assets/"world.bin");
 MissionAudio audio(assets/"audio");Session session(world,assets,audio,false);
 for(int n=0;n<500;++n)session.field(0);
 for(auto& a:session.scenario.actors)a.model=0;
 session.scenario.civilians.slots.clear();session.panel.radio.clear();
 const int texture=world.textures.begin()->first;
 auto& t=world.textures.begin()->second;
 for(std::size_t i=0;i<t.rgba.size();i+=4){t.rgba[i]=t.rgba[i+1]=t.rgba[i+2]=64;t.rgba[i+3]=255;}
 for(auto& region:world.regions) {
  region.force_field={};region.replacements.clear();
  auto& mesh=region.geometry;
  for(auto& batch:mesh.batches)batch.texture=texture;
  for(std::size_t i=0;i<mesh.vertices.size();++i) {
   mesh.normals[i]={-9459,9456,-9459,1};
   mesh.vertices[i].r=mesh.vertices[i].g=mesh.vertices[i].b=float((54+47.*(9456+9459+9459)/16384)/128);
  }
 }
 auto& light=const_cast<ScriptLighting&>(session.scenario.lighting());
 light.command(false,{255,255,255},0,session.scenario.lighting_clock());
 light.command(true,{255,255,255},0,session.scenario.lighting_clock());
 Renderer renderer(window,world,assets/"hud.bin");renderer.frame(session.scenario,session.flight,session.panel);
 std::vector<unsigned char> rgb(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
 unsigned bright=0;int highest=0;
 for(std::size_t i=0;i<rgb.size();i+=3)if(rgb[i]==rgb[i+1]&&rgb[i]==rgb[i+2]) {highest=std::max(highest,int(rgb[i]));bright+=rgb[i]>=124&&rgb[i]<=128;}
 if(bright<1000 || highest>128)throw std::runtime_error("Texture modulation clamped before multiplying the64-gray material");
 std::cout<<"overbright_pixels "<<bright<<" maximum "<<highest<<" source_texture 64\n";return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
