// Private continuous-render CPU and resident-memory attribution fixture.
// No player INI is loaded; all settings are the original presentation.
#include "session.hpp"
#include <SDL.h>
#include <ctime>
#include <fstream>
#include <iostream>
#include <malloc.h>
#include <sys/resource.h>
using namespace woj::mission;
namespace fs=std::filesystem;
static double cpu(){timespec t{};clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static double wall(){timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static void memory(const fs::path& out,const char* phase){
 std::ifstream in("/proc/self/smaps");std::ofstream f(out/(std::string(phase)+".smaps"));f<<in.rdbuf();
 auto m=mallinfo2();std::cout<<"memory "<<phase<<" malloc_used "<<m.uordblks<<" malloc_free "<<m.fordblks<<" mmap "<<m.hblkhd<<'\n';
}
int main(int argc,char**argv)try{
 if(argc!=4)return 2;const fs::path assets=fs::absolute(argv[1]),out=fs::absolute(argv[2]);const int count=std::stoi(argv[3]);fs::create_directories(out);
 memory(out,"startup");auto world=load_world(assets/"world.bin");memory(out,"world");
 size_t used=0,capacity=0;auto mesh_memory=[&](const WorldMesh&m){used+=m.vertices.size()*sizeof(WorldVertex);capacity+=m.vertices.capacity()*sizeof(WorldVertex);};
 for(const auto&[id,m]:world.models)mesh_memory(m);for(const auto&r:world.regions){mesh_memory(r.geometry);mesh_memory(r.force_field);for(const auto&q:r.replacements)mesh_memory(q.geometry);}for(const auto&[id,parts]:world.fragments)for(const auto&[key,f]:parts)mesh_memory(f.mesh);for(const auto&m:world.sky.lit_models)mesh_memory(m);mesh_memory(world.sky.far_background);mesh_memory(world.sky.near_background);
 std::cout<<"geometry vertex_used "<<used<<" vertex_capacity "<<capacity<<'\n';
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
 SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,1);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,4);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);request_colour_depth();
 auto* win=SDL_CreateWindow("Private profile",0,0,1024,768,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!win||!SDL_GL_CreateContext(win))throw std::runtime_error(SDL_GetError());SDL_GL_SetSwapInterval(0);
 std::cout<<"driver "<<glGetString(GL_RENDERER)<<" version "<<glGetString(GL_VERSION)<<'\n';memory(out,"context");
 MissionAudio audio(assets/"audio");memory(out,"audio");Session s(world,assets,audio,false);memory(out,"session");
 const auto settings=woj::display::source99_presentation();
 Renderer renderer(win,world,assets/"hud.bin");renderer.set_presentation({false,false,false,0,false});renderer.set_graphics(woj::display::AntiAliasing::off,woj::display::TextureFiltering::nearest,view_range(settings),woj::display::Haze::original,false,0);renderer.set_shadows(settings);memory(out,"renderer");
 bool pressed=false;for(int n=0;n<100;++n){unsigned pad=s.panel.screen==Screen::training&&!pressed?1:0;pressed=pad;s.field(pad);}renderer.frame(s.scenario,s.flight,s.panel);glFinish();memory(out,"warm");renderer.capture(out/"before.ppm");
 auto bench=[&](const char* label,auto fn){double c=cpu(),w=wall();for(int n=0;n<count;++n)fn(n);glFinish();std::cout<<"phase "<<label<<" count "<<count<<" thread_cpu_s "<<cpu()-c<<" wall_s "<<wall()-w<<'\n';};
 bench("render",[&](int){renderer.frame(s.scenario,s.flight,s.panel);glFlush();});memory(out,"rendered");
 bench("simulation",[&](int n){s.field(s.panel.screen==Screen::training ? (n%2?1:0) : (n%100<50?0:0x40));});memory(out,"simulated");
 bench("combined",[&](int n){s.field(s.panel.screen==Screen::training ? (n%2?1:0) : (n%100<50?0:0x40));renderer.frame(s.scenario,s.flight,s.panel);glFlush();});memory(out,"combined");renderer.capture(out/"after.ppm");s.report(std::cout);
 if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error");return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
