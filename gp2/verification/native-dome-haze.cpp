// Read a vertical strip from the actual Furthest shader. Optional arguments
// are imported mission directories, or "-" for a stream of PAL profiles
// (columns rows ceiling R G B). No game profile or disc is required.
#include "graphics.hpp"
#include "view_depth.hpp"
#include "world.hpp"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;
namespace {
constexpr int rows=150;
using Strip=std::array<std::array<unsigned char,4>,rows>;
int profiles=0;

// The centre of row i has a slope of (i+.5)/1000 above horizontal.
Strip draw(SceneShader& shader,bool sky,float z) {
    shader.sky(sky);
    glColor3f(0,0,0);
    glBegin(GL_QUADS);
    glVertex3f(-z,-z,-z);glVertex3f(z,-z,-z);
    glVertex3f(z,z,-z);glVertex3f(-z,z,-z);
    glEnd();
    Strip strip;
    glReadPixels(0,0,1,rows,GL_RGBA,GL_UNSIGNED_BYTE,strip.data());
    if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("OpenGL readback failed");
    return strip;
}

void check(SceneShader& shader,double height,double footprint,double wall,std::array<uint8_t,3> rgb) {
    const double view[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    const float w=float(wall),walls[]={-w,w,-w,w};
    const auto air=gp_haze_tune(8388608,footprint,1,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL);
    SceneShader::Haze h{};
    h.up[1]=1;h.base=h.span=float(.4*height);h.radius=8388608;h.density=float(air.density);
    for(int k=0;k<3;++k)h.colour[k]=std::min(1.f,rgb[k]*2.13f/255.f);
    // Return to 80% last to check that the previous reference is cleared.
    for(double altitude:{.85,.90,.995,.999,1.,1.005,.80}) {
        const double gap=height*(1-altitude);
        h.camera_y=float(height*altitude);
        shader.dome(view,walls,float(gap),float(height),float(air.veil));
        shader.haze(&h);
        const auto sky=draw(shader,true,1000),far=draw(shader,false,1000000),near=draw(shader,false,1024);
        const double reference=height*(.15+5*std::pow(std::max(.9-altitude,0.),2));
        for(int i=0;i<rows;++i) {
            const double angle=std::atan((i+.5)/1000.),up=std::sin(angle);
            const double limit=std::min(wall/std::cos(angle),double(h.radius));
            const double physical=std::min(limit,std::max(0.,gap)/up);
            auto opacity=[&](double len){return 1-std::exp(-air.density*len-std::pow(air.veil*len,2));};
            const double u=std::min(1.,up/std::sin(6*std::acos(-1.)/180));
            const double blend=1-u*u*(3-2*u);
            const double back=opacity(physical)*(1-blend)+opacity(std::min(limit,reference/up))*blend;
            const double front=opacity(std::min(physical,1024/std::cos(angle)));
            for(int k=0;k<3;++k) {
                const double gain=h.colour[k]*255;
                // Compare in RGB8. The last shader operation adds half a
                // code of dither before the driver's conversion to RGB8.
                if(std::abs(sky[i][k]-std::lround(gain*back))>1 || std::abs(far[i][k]-sky[i][k])>1 ||
                   std::abs(near[i][k]-std::lround(gain*front))>1) {
                    std::cerr<<"height "<<height<<" altitude "<<altitude<<" row "<<i<<" channel "<<k
                             <<" sky "<<int(sky[i][k])<<" faded "<<int(far[i][k])<<" expected "<<gain*back
                             <<" nearby "<<int(near[i][k])<<" expected "<<gain*front<<'\n';
                    throw std::runtime_error("Dome haze mismatch");
                }
            }
        }
    }
    ++profiles;
}
}

int main(int argc,char** argv) try {
    if(SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
    request_colour_depth();
    auto* window=SDL_CreateWindow("Dome haze",0,0,16,rows,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    const auto caps=query_caps();
    if(!caps.atmosphere_shaders || !prepare_colour_output().full())
        throw std::runtime_error("This check needs atmospheric shaders and RGB8");
    std::string why;
    auto shader=SceneShader::create(caps,{false,true,true,false,false,true},why);
    if(!shader)throw std::runtime_error(why);
    glViewport(0,0,1,rows);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-.01,.01,0,rows/1000.,1,2000000);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glEnable(GL_FOG);glFogf(GL_FOG_START,100000);glFogf(GL_FOG_END,200000);
    shader->begin();
    for(int height:{65536,131072,196608,262144}) {
        check(*shader,height,1310720,655360,{71,81,89});
        check(*shader,height,393216,16384,{30,0,0});
    }
    for(int i=1;i<argc;++i) {
        if(std::string(argv[i])=="-") {
            const int before=profiles;
            int x,z,top,r,g,b;
            while(std::cin>>x) {
                if(!(std::cin>>z>>top>>r>>g>>b) || top<=0 || std::min({r,g,b})<0 || std::max({r,g,b})>255)
                    throw std::runtime_error("Invalid dome profile");
                const auto range=furthest_range(x*131072.,z*131072.);
                if(!range.furthest)throw std::runtime_error("Invalid dome dimensions");
                check(*shader,top,range.footprint,(z-2)*65536.,{uint8_t(r),uint8_t(g),uint8_t(b)});
            }
            if(!std::cin.eof() || profiles==before)throw std::runtime_error("Missing or malformed profiles");
            continue;
        }
        const auto world=load_world(std::filesystem::path(argv[i])/"world.bin");
        if(!world.sky.stars.empty())continue;
        for(const auto& r:world.regions) {
            const auto& b=r.domain;
            const auto range=furthest_range(b.max.x-b.min.x,b.max.z-b.min.z);
            if(!range.furthest || r.play_bounds.max.y<=0)throw std::runtime_error("Invalid dome");
            check(*shader,r.play_bounds.max.y,range.footprint,(r.play_bounds.max.z-r.play_bounds.min.z)/2,r.sky_colour);
        }
    }
    shader->end();shader.reset();SDL_DestroyWindow(window);SDL_Quit();
    std::cout<<profiles<<" profiles passed, 7 altitudes, 150 rays each, sky / faded / near\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
