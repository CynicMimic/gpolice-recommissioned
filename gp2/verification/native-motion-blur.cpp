// Analytic foreground motion over a stationary surface; exercise the shipping
// material shader, motion attachment, tile reductions and final reconstruction.
#include "graphics.hpp"
#include <SDL.h>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <vector>
#include <stdexcept>
using namespace woj::mission;
namespace {
using Pixel=std::array<unsigned char,4>;
Pixel pixel(int x,int y) {Pixel p;glReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,p.data());return p;}
int checks=0;
void check(bool value,const char* why) {if(!value)throw std::runtime_error(why);++checks;}
void quad(int w,int h,float left,float right,float z,int r,int g,int b) {
    const float x0=(2*left/w-1)*z,x1=(2*right/w-1)*z,y=float(h)/w*z;
    glColor3ub(r,g,b);glBegin(GL_QUADS);
    glVertex3f(x0,-y,-z);glVertex3f(x1,-y,-z);glVertex3f(x1,y,-z);glVertex3f(x0,y,-z);glEnd();
}
void run(woj::display::AntiAliasing aa,bool bloom) {
    const auto caps=query_caps();
    SceneTarget target(aa,caps,bloom);
    std::string error;
    auto material=SceneShader::create(caps,{false,false,false,bloom,true},error);
    if(!material)throw std::runtime_error(error);
    for(const int w:{320,317}) {
        constexpr int h=177;const int rect[]={0,0,w,h};
        check(target.prepare_motion(w,h),"failed to prepare motion target");
        check(target.begin(w,h,true),"failed to bind motion target");
        glViewport(0,0,w,h);glDisable(GL_SCISSOR_TEST);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
        glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);glDisable(GL_FOG);glDisable(GL_ALPHA_TEST);
        glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-1,1,-double(h)/w,double(h)/w,1,1024);
        glMatrixMode(GL_MODELVIEW);glLoadIdentity();material->begin();
        std::array<float,16> past{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        material->motion_view(past.data(),1);quad(w,h,0,w,100,0,0,130);
        // The red aircraft moved 14 pixels right. The white cockpit post in
        // front of the trail has no movement in screen space.
        past[12]=-28.f*20/w;material->motion_view(past.data(),1);quad(w,h,150,200,20,240,0,0);
        material->motion_view(nullptr,2);quad(w,h,144,146,10,255,255,255);
        material->end();target.finish(10.f/14,rect);
        const auto tail=pixel(147,85),far=pixel(100,85),nose=pixel(207,85),hull=pixel(175,85),post=pixel(144,85);
        check(tail[0]>30 && tail[0]<125 && tail[2]>45,"object failed to leave a weighted trail on stationary background");
        check(far[0]<3 && far[2]>=128,"unrelated background received foreground colour");
        check(nose[0]<4,"foreground trailed ahead of its motion");
        check(hull[0]>=238 && hull[2]<3,"stationary object interior changed brightness");
        check(post[0]>245 && post[1]>245 && post[2]>245,"cockpit post lost its leading colour");
        check(glGetError()==GL_NO_ERROR,"motion path left an OpenGL error");
    }
}
// The faster red craft moves right just above the slower, left-moving green
// craft. Both occupy the same velocity neighbourhood. The green craft's last
// historical sample lands exactly halfway across its silhouette at x=154.
void run_crossing(const char* capture) {
    constexpr int w=320,h=177;
    const int rect[]={0,0,w,h};
    const auto caps=query_caps();
    SceneTarget target(woj::display::AntiAliasing::off,caps);
    std::string error;
    auto material=SceneShader::create(caps,{false,false,false,false,true},error);
    if(!material || !target.prepare_motion(w,h) || !target.begin(w,h,true))
        throw std::runtime_error("crossing fixture setup failed: "+error);
    glViewport(0,0,w,h);glDisable(GL_SCISSOR_TEST);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);glDisable(GL_FOG);glDisable(GL_ALPHA_TEST);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-1,1,-double(h)/w,double(h)/w,1,1024);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();material->begin();
    std::array<float,16> eye{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    material->motion_view(eye.data(),1);quad(w,h,0,w,100,0,0,130);
    glEnable(GL_SCISSOR_TEST);glScissor(0,88,w,18);
    eye[12]=-28.f*20/w;material->motion_view(eye.data(),1);quad(w,h,150,195,20,240,0,0);
    glScissor(0,66,w,22);
    eye[12]=21.f*30/w;material->motion_view(eye.data(),1);quad(w,h,112,144,30,0,240,0);
    glDisable(GL_SCISSOR_TEST);material->end();target.finish(10.f/14,rect);
    if(capture){
        std::vector<unsigned char> rgb(w*h*3);
        glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
        std::ofstream out(capture,std::ios::binary);out<<"P6\n"<<w<<" "<<h<<"\n255\n";
        for(int y=h-1;y>=0;--y)out.write(reinterpret_cast<const char*>(rgb.data()+y*w*3),w*3);
        if(!out)throw std::runtime_error("could not write crossing capture");
    }
    const auto red=pixel(147,92),green=pixel(145,84),edge=pixel(154,84),outside=pixel(155,84);
    std::cout<<"crossing red="<<int(red[0])<<" green="<<int(green[1])<<" half-covered tip="<<int(edge[1])
             <<" outside="<<int(outside[1])<<"\n";
    check(red[0]>36 && green[1]>60,"one moving silhouette erased a crossing trajectory");
    check(edge[1]>=5 && edge[1]<=10,"fractional foreground coverage snapped at a pixel edge");
    check(outside[1]<2 && green[0]<2,"unrelated foreground leaked into the trail");
    // At x=120 only the earliest shutter time sees both craft. Alternating
    // their depth must alternate the visible colour at that instant.
    for(bool green_front:{false,true}){
        check(target.begin(w,h,true),"crossing depth target unavailable");
        glViewport(0,0,w,h);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);material->begin();
        eye[12]=0;material->motion_view(eye.data(),1);quad(w,h,0,w,100,0,0,130);
        float red_z=green_front?30.f:20.f,green_z=green_front?20.f:30.f;
        eye[12]=-28.f*red_z/w;material->motion_view(eye.data(),1);quad(w,h,132,150,red_z,240,0,0);
        eye[12]=24.f*green_z/w;material->motion_view(eye.data(),1);quad(w,h,100,110,green_z,0,240,0);
        material->end();target.finish(10.f/14,rect);
        const auto crossed=pixel(120,84);
        check(crossed[green_front?1:0]>20 && crossed[green_front?0:1]<2,"farther crossing silhouette covered the nearer craft");
    }
    check(glGetError()==GL_NO_ERROR,"crossing shutter left a GL error");
}

// A moving foreground edge over constant blue has an analytic exposure.
// Sample at 400 Hz so the shutter needs both exact and fractional time taps.
void run_history() {
    constexpr int w=320,h=177;
    const int rect[]={0,0,w,h};
    const std::array<int,12> view{0,0,w,h};
    const auto caps=query_caps();
    SceneTarget target(woj::display::AntiAliasing::off,caps);
    std::string error;
    auto material=SceneShader::create(caps,{false,false,false,false,true},error);
    if(!material || !target.prepare_motion(w,h))throw std::runtime_error("history setup failed: "+error);
    bool temporal=false;
    for(int n=0;n<=16;++n){
        const double t=n*2.5;
        temporal=target.plan_history(t,10,14,view);
        check(target.begin(w,h,!temporal),"history scene target unavailable");
        glViewport(0,0,w,h);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glClearColor(0,0,0,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glDisable(GL_BLEND);
        glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-1,1,-double(h)/w,double(h)/w,1,1024);
        glMatrixMode(GL_MODELVIEW);glLoadIdentity();material->begin();
        const std::array<float,16> eye{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        if(!temporal)material->motion_view(eye.data(),1);
        quad(w,h,0,w,100,0,0,130);
        quad(w,h,float(100+t),float(135+t),20,240,0,0);
        if(!temporal)material->motion_view(nullptr,2);
        quad(w,h,144,146,10,15*n,255,255);
        material->end();target.finish(10.f/14,!temporal?rect:nullptr);
    }
    check(temporal,"dense presents did not use real scene samples");
    // x=132 is red at 26 ms and 30 ms, blue at 36 ms and 40 ms.
    const auto tail=pixel(132,85),post=pixel(144,85),far=pixel(70,85);
    check(std::abs(int(tail[0])-29)<=1 && std::abs(int(tail[2])-114)<=2,"historical shutter weights or timing drifted");
    check(post[0]==240 && post[1]==255,"changing cockpit illumination was smeared");
    check(far[0]==0 && far[2]==130,"stationary historical colour drifted");
    check(!target.plan_history(70,10,14,view),"a slow frame retained exposure history");
    target.reset_history();
    check(!target.plan_history(72,10,14,view),"a cut retained historical colours");
    check(glGetError()==GL_NO_ERROR,"historical exposure left a GL error");
}

}
int main(int argc,char** argv) try {
    if(argc!=1 && !(argc==3 && std::string(argv[1])=="--capture-crossing"))return 2;
    if(SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
    auto* window=SDL_CreateWindow("Private motion check",0,0,320,177,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    while(glGetError()!=GL_NO_ERROR){}
    run(woj::display::AntiAliasing::off,false);run(woj::display::AntiAliasing::smaa,true);
    run(woj::display::AntiAliasing::msaa2,true);run(woj::display::AntiAliasing::msaa4,false);
    run_history();run_crossing(argc==3?argv[2]:nullptr);
    std::cout<<checks<<" motion reconstruction checks passed\n";SDL_DestroyWindow(window);SDL_Quit();return 0;
} catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
