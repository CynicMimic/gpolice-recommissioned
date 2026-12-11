// Analytic checks of the Remastered flight blur (docs/FRONTEND-BLUR.md): the
// shipping scene shader's motion attachment, the tile reductions and the
// trailing gather. The gather jitters its sample times per pixel, so trail
// colours are averaged down a column and compared with the mean of the same
// jittered estimate, computed here exactly.
#include "graphics.hpp"
#include "shutter_shader.hpp"
#include <SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <memory>
#include <iostream>
#include <vector>
#include <stdexcept>
using namespace woj::mission;
namespace {
using Pixel=std::array<unsigned char,4>;
// 240 rows let a 6 pixel move fit within the longest trail at Blur Intensity
// 50 % (3 % of the height), the 10 December 2026 blur most checks use.
constexpr int w0=320,h=240;
Pixel pixel(int x,int y) {Pixel p;glReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,p.data());return p;}
int checks=0;
void check(bool value,const std::string& why) {if(!value)throw std::runtime_error(why);++checks;}
// Mean of one channel over rows y0..y1 of column x.
double column(int x,int y0,int y1,int channel) {
    double sum=0;for(int y=y0;y<=y1;++y)sum+=pixel(x,y)[channel];
    return sum/(y1-y0+1);
}
void near(double got,double expected,double tolerance,const std::string& why) {
    check(std::abs(got-expected)<=tolerance,why+": got "+std::to_string(got)+", expected "+std::to_string(expected));
}
// The gather's sample count for the fastest nearby trail.
int samples(double length) {return int(std::clamp(std::ceil(length/2.5),3.,24.));}
// The gather's trailing exposure (weight 1 - t, t = 0 at the presented pose)
// with `count` samples at (i + j) / count, averaged over the jitter j.
// at(t) is the colour at time t, or negative for a dropped sample.
template<class F> double exposure(int count,F at) {
    constexpr int steps=4000;double mean=0;
    for(int k=0;k<steps;++k) {
        const double j=(k+.5)/steps;double sum=0,total=0;
        for(int i=0;i<count;++i) {
            const double t=(i+j)/count,c=at(t);
            if(c>=0){sum+=(1-t)*c;total+=1-t;}
        }
        mean+=total>0?sum/total:at(0);
    }
    return mean/steps;
}
// A surface whose back edge now lies at `edge`, having moved `length`
// pixels towards larger x, covers the pixel centre x + 0.5 for t >= d / length.
double behind(double edge,int x,double length,double colour) {
    const double start=(edge-(x+.5))/length;
    return exposure(samples(length),[&](double t){return t>=start?colour:0.;});
}
// A vertical band from x=left to x=right at view depth z, full height when
// rows is null, else between rows[0] and rows[1].
void quad(int w,float left,float right,float z,int r,int g,int b,const int* rows=nullptr) {
    const float x0=(2*left/w-1)*z,x1=(2*right/w-1)*z;
    const float y0=rows?(2.f*rows[0]/h-1)*float(h)/w*z:-float(h)/w*z,y1=rows?(2.f*rows[1]/h-1)*float(h)/w*z:float(h)/w*z;
    glColor3ub(r,g,b);glBegin(GL_QUADS);
    glVertex3f(x0,y0,-z);glVertex3f(x1,y0,-z);glVertex3f(x1,y1,-z);glVertex3f(x0,y1,-z);glEnd();
}
// The previous pose of a band at depth z that moved `pixels` towards larger x.
std::array<float,16> moved(int w,float pixels,float z) {
    std::array<float,16> m{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    m[12]=-2*pixels*z/w;return m;
}
struct Fixture {
    SceneTarget target;
    std::unique_ptr<SceneShader> material;
    Fixture(woj::display::AntiAliasing aa,bool bloom):target(aa,query_caps(),bloom) {
        std::string error;
        material=SceneShader::create(query_caps(),{false,false,false,bloom,true},error);
        if(!material)throw std::runtime_error(error);
    }
    void begin(int w) {
        check(target.prepare_motion(w,h),"failed to prepare the motion target");
        check(target.begin(w,h,true),"failed to bind the motion target");
        glViewport(0,0,w,h);glDisable(GL_SCISSOR_TEST);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
        glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);glDisable(GL_FOG);glDisable(GL_ALPHA_TEST);
        glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-1,1,-double(h)/w,double(h)/w,1,1024);
        glMatrixMode(GL_MODELVIEW);glLoadIdentity();material->begin();
    }
    void finish(int w,int intensity=50) {
        const int rect[]={0,0,w,h};
        material->end();target.set_blur_intensity(intensity);target.finish(rect);
    }
};
// The longest trail at full intensity and at the 50 % most checks use.
const double full=std::max(4.f,shutter_shader::longest_trail*h),longest=full*.5;

// A red craft moved 6 pixels right over a still blue surface. A white cockpit
// post (motion mode 2) stands in its trail.
void run(woj::display::AntiAliasing aa,bool bloom) {
    Fixture f(aa,bloom);
    for(const int w:{w0,317}) {
        f.begin(w);
        const auto still=moved(w,0,100);
        f.material->motion_view(still.data(),1);quad(w,0,w,100,0,0,130);
        const auto craft=moved(w,6,20);
        f.material->motion_view(craft.data(),1);quad(w,150,200,20,240,0,0);
        f.material->motion_view(nullptr,2);quad(w,144,146,10,255,255,255);
        f.finish(w);
        const std::string mode=std::string(aa==woj::display::AntiAliasing::off?"off":aa==woj::display::AntiAliasing::smaa?"SMAA":"MSAA")+
            (bloom?" + bloom":"")+" at "+std::to_string(w)+" wide";
        for(int x:{147,148,149})near(column(x,20,156,0),behind(150,x,6,240),8,"trail behind the craft ("+mode+")");
        check(column(147,20,156,0)<column(149,20,156,0),"the trail does not fade away from the craft ("+mode+")");
        // The leading edge is the presented pose: the craft covered it only
        // near the end of the exposure.
        near(column(198,20,156,0),exposure(3,[](double t){return 198.5+6*t<200?240.:0.;}),8,"leading edge exposure ("+mode+")");
        for(int y:{30,88,150}) {
            const auto far=pixel(100,y),nose=pixel(201,y),hull=pixel(175,y),post=pixel(145,y);
            check(far[0]==0 && std::abs(int(far[2])-130)<=1,"a still surface away from motion changed ("+mode+")");
            check(nose[0]<2 && std::abs(int(nose[2])-130)<=1,"the craft trailed ahead of its motion ("+mode+")");
            check(std::abs(int(hull[0])-240)<=2 && hull[2]<3,"the craft's interior changed ("+mode+")");
            check(post[0]>250 && post[1]>250 && post[2]>250,"the cockpit post was blurred ("+mode+")");
        }
        check(glGetError()==GL_NO_ERROR,"the flight blur left an OpenGL error ("+mode+")");
    }
}

// Trails stop at the longest trail however far a surface moved.
void run_limit() {
    Fixture f(woj::display::AntiAliasing::off,false);
    f.begin(w0);
    const auto still=moved(w0,0,100);
    f.material->motion_view(still.data(),1);quad(w0,0,w0,100,0,0,130);
    const auto craft=moved(w0,40,20);
    f.material->motion_view(craft.data(),1);quad(w0,150,200,20,240,0,0);
    f.finish(w0);
    near(column(146,20,156,0),behind(150,146,longest,240),8,"a fast craft's trail is not limited");
    const int beyond=int(std::floor(150-longest))-2;
    check(column(beyond,20,156,0)<1,"a trail reached past the longest trail");
}

// Blur Intensity doubles every displacement at 100 % and scales it in
// proportion below: a 3 pixel move trails 6 pixels at 100 %, and a 6 pixel
// move trails 3 pixels at 25 %. The longest trail follows the intensity.
void run_intensity() {
    Fixture f(woj::display::AntiAliasing::off,false);
    const auto still=moved(w0,0,100);
    for(const auto [intensity,move]:{std::pair{100,3},std::pair{25,6}}) {
        f.begin(w0);
        f.material->motion_view(still.data(),1);quad(w0,0,w0,100,0,0,130);
        const auto craft=moved(w0,float(move),20);
        f.material->motion_view(craft.data(),1);quad(w0,150,200,20,240,0,0);
        f.finish(w0,intensity);
        const std::string at=" at "+std::to_string(intensity)+" %";
        const double trail=move*intensity/50.;
        for(int x:{147,148,149})near(column(x,20,156,0),behind(150,x,trail,240),8,"the trail does not scale with the intensity"+at);
        check(column(143,20,156,0)<1,"a trail reached past its scaled length"+at);
    }
    for(const int intensity:{100,10}) {
        f.begin(w0);
        f.material->motion_view(still.data(),1);quad(w0,0,w0,100,0,0,130);
        const auto craft=moved(w0,40,20);
        f.material->motion_view(craft.data(),1);quad(w0,150,200,20,240,0,0);
        f.finish(w0,intensity);
        const double cap=full*intensity/100;
        const std::string at=" at "+std::to_string(intensity)+" %";
        // At 10 % the 1.4 pixel limit is below the 2 pixels an edge must move
        // against what lies behind it before it spills: no trail at all.
        if(intensity==100)near(column(146,20,156,0),behind(150,146,cap,240),8,"a fast craft's trail is not limited"+at);
        check(column(int(std::floor(150-cap))-2,20,156,0)<1,"a trail reached past the longest trail"+at);
    }
    check(glGetError()==GL_NO_ERROR,"the intensity check left an OpenGL error");
}

// The camera moved: the whole world shifted 6 pixels right. Blue meets green
// at x=151, behind a white cockpit post at x=149..151. The post stays sharp,
// lends no colour, and the world keeps blurring past it.
void run_cockpit() {
    Fixture f(woj::display::AntiAliasing::off,false);
    f.begin(w0);
    const auto world=moved(w0,6,100);
    f.material->motion_view(world.data(),1);
    quad(w0,0,151,100,0,0,130);quad(w0,151,w0,100,0,200,0);
    f.material->motion_view(nullptr,2);quad(w0,149,151,10,255,255,255);
    f.finish(w0);
    for(int y:{30,88,150}) {
        const auto post=pixel(150,y);
        check(post[0]>250 && post[1]>250 && post[2]>250,"the cockpit post was blurred");
    }
    check(column(147,20,156,0)<1.5,"the cockpit post smeared into the world");
    // Samples behind the post are dropped: 147.5 + 6t reaches the post for
    // 1/4 <= t < 7/12 and the green world after it.
    const double green=exposure(3,[](double t){return t<.25?0.:t<7./12?-1.:200.;});
    near(column(147,20,156,1),green,8,"the world does not blur past the cockpit post");
}

// The red craft moves right above the green craft, which moves left. Both
// share one velocity neighbourhood and each keeps its own trail.
void run_crossing(const char* capture) {
    Fixture f(woj::display::AntiAliasing::off,false);
    f.begin(w0);
    const auto still=moved(w0,0,100);
    f.material->motion_view(still.data(),1);quad(w0,0,w0,100,0,0,130);
    const int upper[]={88,106},lower[]={66,88};
    const auto red=moved(w0,6,20),green=moved(w0,-6,30);
    f.material->motion_view(red.data(),1);quad(w0,150,195,20,240,0,0,upper);
    f.material->motion_view(green.data(),1);quad(w0,112,144,30,0,240,0,lower);
    f.finish(w0);
    if(capture){
        std::vector<unsigned char> rgb(w0*h*3);
        glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,w0,h,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
        std::ofstream out(capture,std::ios::binary);out<<"P6\n"<<w0<<" "<<h<<"\n255\n";
        for(int y=h-1;y>=0;--y)out.write(reinterpret_cast<const char*>(rgb.data()+y*w0*3),w0*3);
        if(!out)throw std::runtime_error("could not write the crossing capture");
    }
    near(column(147,91,103,0),behind(150,147,6,240),14,"the red craft lost its trail beside the green craft");
    // The green craft moves left: its trail lies right of x=144.
    near(column(146,69,85,1),behind(-144,-147,6,240),14,"the green craft lost its trail beside the red craft");
    check(column(147,69,85,0)<1 && column(147,91,103,1)<1,"one craft's colour leaked into the other's trail");
    // At x=117 the red craft (moving right from x=121) arrives for t >= 7/12
    // and the green craft (moving left from x=113) for t >= 3/4. Whichever is
    // nearer covers the other.
    for(bool green_front:{false,true}){
        f.begin(w0);
        f.material->motion_view(still.data(),1);quad(w0,0,w0,100,0,0,130);
        const float red_z=green_front?30.f:20.f,green_z=green_front?20.f:30.f;
        const auto r=moved(w0,6,red_z),g=moved(w0,-6,green_z);
        f.material->motion_view(r.data(),1);quad(w0,121,140,red_z,240,0,0);
        f.material->motion_view(g.data(),1);quad(w0,100,113,green_z,0,240,0);
        f.finish(w0);
        const double reds=column(117,20,156,0),greens=column(117,20,156,1);
        if(green_front) {
            near(greens,exposure(3,[](double t){return t>=.75?240.:0.;}),8,"the nearer green craft did not cover the red one");
            near(reds,exposure(3,[](double t){return t>=7./12 && t<.75?240.:0.;}),8,"the farther red craft vanished");
        } else {
            near(reds,exposure(3,[](double t){return t>=7./12?240.:0.;}),8,"the nearer red craft did not cover the green one");
            check(greens<1.5,"the farther green craft showed through the nearer red one");
        }
    }
    check(glGetError()==GL_NO_ERROR,"the crossing check left an OpenGL error");
}

}
int main(int argc,char** argv) try {
    if(argc!=1 && !(argc==3 && std::string(argv[1])=="--capture-crossing"))return 2;
    if(SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
    auto* window=SDL_CreateWindow("Private motion check",0,0,w0,h,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    while(glGetError()!=GL_NO_ERROR){}
    run(woj::display::AntiAliasing::off,false);run(woj::display::AntiAliasing::smaa,true);
    run(woj::display::AntiAliasing::msaa2,true);run(woj::display::AntiAliasing::msaa4,false);
    run_limit();run_intensity();run_cockpit();run_crossing(argc==3?argv[2]:nullptr);
    std::cout<<checks<<" flight blur checks passed (trails up to "<<full<<" px at full intensity, "<<h<<" rows)\n";
    SDL_DestroyWindow(window);SDL_Quit();return 0;
} catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
