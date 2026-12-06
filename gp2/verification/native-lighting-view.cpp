#include "session.hpp"
#include <chrono>
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=2)return 2;
 SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private lighting check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 auto context=SDL_GL_CreateContext(window);
 auto assets=std::filesystem::path(argv[1]);auto world=load_world(assets/"world.bin");
 MissionAudio audio(assets/"audio");Session session(world,assets,audio,false);
 for(int n=0;n<500;++n)session.field(0);
 if(!session.scenario.cinematic || world.regions[0].geometry.normals.empty())throw std::runtime_error("Expected cinematic lighting fixture");
 Renderer renderer(window,world,assets/"hud.bin");
 auto frame=[&]{renderer.frame(session.scenario,session.flight,session.panel);std::vector<unsigned char> bytes(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,bytes.data());return bytes;};
 auto original=frame();auto saved=session.scenario.lighting();
 // Isolated renderer fixture: force only the source light command state.
 auto& light=const_cast<ScriptLighting&>(session.scenario.lighting());
 light.command(false,{0,0,0},0,session.scenario.lighting_clock());
 light.command(true,{0,0,0},0,session.scenario.lighting_clock());
 auto blackout=frame();if(blackout!=frame())throw std::runtime_error("Cached lighting changed the steady frame");
 light=saved;if(original!=frame())throw std::runtime_error("Restored lighting differs from initial frame");
 size_t changed=0;for(size_t i=0;i<original.size();i+=3)changed+=original[i]!=blackout[i]||original[i+1]!=blackout[i+1]||original[i+2]!=blackout[i+2];
 if(changed<10000)throw std::runtime_error("Light commands did not recolour the visible world");
 auto start=std::chrono::steady_clock::now();for(int i=0;i<30;++i)renderer.frame(session.scenario,session.flight,session.panel);glFinish();
 std::cout<<"changed_pixels "<<changed<<" cached_and_restored_equal 1 mean_steady_frame_ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/30<<"\n";
 return 0;
} catch(const std::exception& error){std::cerr<<error.what()<<"\n";return 1;}
