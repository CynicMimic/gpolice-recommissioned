// Inspect the inside of every ceiling in the supplied PAL mission imports.
// Keep both field renderers intact. Remove the rest of the world and aim
// upwards from the centre so neither the city nor a wall can pass this test.
#include "mission_files.hpp"
#include "render.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;
namespace {
constexpr int width=320,height=240;

void check(SDL_Window* window,const std::filesystem::path& dir) {
    auto world=load_world(dir/"world.bin");
    if(!world.sky.stars.empty())return;
    const auto files=load_mission_files(dir);
    Scenario scene(files.script,files.objectives,files.profiles,nullptr,false,nullptr,1,false,files.custom_required,true);
    for(auto& actor:scene.actors)actor.active=false;
    for(auto& region:world.regions) {
        region.geometry={};
        region.replacements.clear();
    }
    Renderer renderer(window,world,dir/"hud.bin");
    renderer.set_graphics(woj::display::AntiAliasing::off,woj::display::TextureFiltering::nearest,
                          {},woj::display::Haze::off);
    Panel panel;
    panel.editor_view=true;
    panel.collision=&world.collision;
    WorldReadback readback;
    readback.read_depth=[]{};
    Flight flight;
    std::vector<unsigned char> pixels(width*height*3);
    for(std::size_t i=0;i<world.regions.size();++i) {
        const auto& region=world.regions[i];
        const auto& b=region.play_bounds;
        panel.world_region=i;
        flight.position={(b.min.x+b.max.x)/2,b.max.y-8192,(b.min.z+b.max.z)/2};
        panel.camera=SceneView{flight.position,0,1.45,0};
        renderer.frame(scene,flight,panel,nullptr,&readback);
        glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Ceiling readback failed");
        int lit=0;
        for(std::size_t p=0;p<pixels.size();p+=3)
            if(pixels[p+2]>pixels[p]+3 && pixels[p+2]>pixels[p+1]+3)++lit;
        std::cout<<files.title<<" region "<<i<<(region.gates.empty()?" mesh ":" gated ")<<lit<<" blue pixels\n";
        if(lit<width*height/20)throw std::runtime_error("Missing blue ceiling grid");
    }
}
}

int main(int argc,char** argv) try {
    if(argc<2)throw std::runtime_error("Usage: woj-dome-grid-check MISSION_DIR ...");
    if(SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
    auto* window=SDL_CreateWindow("Dome grid",0,0,width,height,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    for(int i=1;i<argc;++i)check(window,argv[i]);
    SDL_DestroyWindow(window);SDL_Quit();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
