// Stories 3 and 8 (SCES-01625). Fixed animation clock, small camera changes.
// Run offscreen with the private template as argv[2]. No frames are saved.
#include "session.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace woj::mission;
namespace {
constexpr int width=1152,height=720;
struct View {const char* name;Vec3 eye,focus;double roll;};
constexpr View views[]={
    {"dish",   {7088000,63000,4173420},{7125000,35000,4177920}, .23},
    {"back",   {7160000,24000,4174000},{7125000,35000,4177920},-.15},
    {"pipe",   {6489520,37000,4246850},{6483936,48320,4243456},-.30},
    {"pipe2",  {6372200,30500,3953260},{6373376,48320,3969056},-.18},
    {"pipe3",  {6725576,38100,4247856},{6746080,48320,4243456}, .30},
    {"crane",  {7012000,50000,3872567},{7094272,37000,3883008},0},
    {"girder", {6574755,30304,4120300},{6600680,21000,4163558}, .10},
    {"city",   {6759082,55000,4103169},{7127040,30295,3883008}, .11},
    {"tower",  {6778231,80667,4210150},{6733824,57777,4243456},-.27},
    {"road",   {6446128,48658,4162604},{6529137, 4000,4173506},0}
};
// Opposite sides of the corner panels seen in the two Hostage situation
// recordings. Keep the light clock fixed to isolate depth competition.
constexpr View walls[]={
    {"outside", {1928634,14046,918216},{1939500,8700,884565},0},
    {"inside",  {2241159,4070,927296},{2260822,7100,914000},0},
    {"oblique", {2244800,4100,921000},{2260822,6100,914000},.08}
};

using Pixels=std::vector<unsigned char>;
unsigned reversals(const Pixels& a,const Pixels& b,const Pixels& c) {
    // A channel of B must overshoot BOTH neighbours in the same direction.
    // Ordinary movement across a single monotone edge does not count.
    unsigned count=0;
    for(size_t i=0;i<b.size();i+=3) {
        for(size_t k=i;k<i+3;++k) {
            if(b[k]>std::max(a[k],c[k])+15 || b[k]+15<std::min(a[k],c[k])) {
                ++count;
                break;
            }
        }
    }
    return count;
}
}

int main(int argc,char** argv) try {
    const bool story8=argc==4 && std::string(argv[3])=="--story8";
    if(argc!=3 && !story8)throw std::runtime_error("usage: woj-city-flicker-check ASSETS PRIVATE_INI [--story8]");
    const std::filesystem::path assets=argv[1];
    std::ifstream ini(argv[2]);
    std::ostringstream text;
    text<<ini.rdbuf();
    const auto parsed=woj::display::parse(text.str());
    if(!ini || !parsed.problems.empty())throw std::runtime_error("Invalid private INI");
    auto cfg=parsed.settings;
    cfg.view_depth=woj::display::ViewDepth::furthest;
    cfg.effects=woj::display::Effects::high;
    cfg.antialiasing=woj::display::AntiAliasing::off;
    cfg.bloom=false;
    cfg.shadows=0;
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    select_opengl_version(cfg.opengl_version);
    request_opengl_context();
    request_colour_depth();
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    auto* window=SDL_CreateWindow("City stability check",0,0,width,height,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    validate_opengl_context();
    SDL_GL_SetSwapInterval(0);
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session s(world,assets,audio,false);
    s.panel.screen=Screen::flight;
    s.panel.hud_hidden=s.panel.cockpit_hidden=true;
    s.panel.radio.clear();
    s.panel.tutorial.clear();
    s.scenario.returnPlayerView();
    s.panel.world_region=story8?0:2;
    for(auto& actor:s.scenario.actors)actor.active=false;
    Renderer renderer(window,world,assets/"hud.bin");
    renderer.set_presentation({true,true,true,80,true});
    renderer.set_graphics(cfg.antialiasing,cfg.filtering,view_range(cfg),cfg.haze,cfg.bloom,cfg.bloom_strength,{},cfg.effects);
    renderer.set_effects(cfg.effects,0);
    renderer.set_shadows(cfg);
    if(renderer.effects()!=cfg.effects || !renderer.view_range().furthest)
        throw std::runtime_error("This check needs Effects High and Furthest");
    Pixels a(width*height*3),b(a.size()),c(a.size());
    bool ok=true;
    auto sweep=[&](const View& view) {
        unsigned peak=0;
        for(int i=0;i<8;++i) {
            const Vec3 eye{view.eye.x+2*i,view.eye.y+1.3*i,view.eye.z+4*i};
            const auto f=view.focus;
            s.flight.position=eye;
            s.panel.camera=SceneView{eye,std::atan2(f.x-eye.x,f.z-eye.z)+i*.00009,
                std::atan2(f.y-eye.y,std::hypot(f.x-eye.x,f.z-eye.z)),view.roll+i*.00015};
            renderer.frame(s.scenario,s.flight,s.panel);
            glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,c.data());
            if(*std::max_element(c.begin(),c.end())<32)throw std::runtime_error("Empty view");
            if(i>=2)peak=std::max(peak,reversals(a,b,c));
            a.swap(b);
            b.swap(c);
            SDL_GL_SwapWindow(window);
        }
        std::cout<<view.name<<" peak reversals "<<peak<<'\n';
        // Allow for moving subpixel details. A failing view merits inspection.
        if(peak>1000)ok=false;
    };
    if(story8)for(const auto& view:walls)sweep(view);
    else for(const auto& view:views)sweep(view);
    if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("OpenGL error");
    return ok?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
