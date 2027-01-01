// SMAA's edge mask (docs/GRAPHICS.md#smaa-edge-mask) through the game's own
// SceneTarget: the mask changes no pixel, with and without the flight blur and
// bloom, over resizes and empty frames; a driver that refuses the mask's
// stencil buffer draws the same picture; and OpenGL's state is left as it was.
#include "graphics.hpp"
#include <SDL.h>
#include <SDL_opengl.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#ifdef _WIN32
#include <windows.h>
#define setenv(name,value,overwrite) _putenv_s(name,value)
#else
#include <dlfcn.h>
#endif
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace woj::mission;
using woj::display::AntiAliasing;
namespace {
enum class Broken {none,storage,target} broken=Broken::none;
PFNGLRENDERBUFFERSTORAGEPROC real_storage;
PFNGLCHECKFRAMEBUFFERSTATUSPROC real_status;
PFNGLGETFRAMEBUFFERATTACHMENTPARAMETERIVPROC attachment;
int refused=0;
// The scene's own depth buffer and framebuffers go through the same two calls
// and must keep working. The mask's storage is the only one made with no
// framebuffer bound, and its targets are the edges' two-channel texture with a
// stencil buffer.
void APIENTRY storage(GLenum target,GLenum format,GLsizei w,GLsizei h) {
    GLint bound=-1;glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&bound);
    if(broken==Broken::storage && bound==0) {++refused;real_storage(target,format,-1,h);return;}   // a real OpenGL error
    real_storage(target,format,w,h);
}
GLenum APIENTRY status(GLenum target) {
    if(broken==Broken::target) {
        GLint stencil=GL_NONE,blue=-1,colour=GL_NONE;
        attachment(target,GL_STENCIL_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,&stencil);
        attachment(target,GL_COLOR_ATTACHMENT0,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,&colour);
        if(colour!=GL_NONE)attachment(target,GL_COLOR_ATTACHMENT0,GL_FRAMEBUFFER_ATTACHMENT_BLUE_SIZE,&blue);
        if(stencil!=GL_NONE && blue==0) {++refused;return GL_FRAMEBUFFER_UNSUPPORTED;}
    }
    return real_status(target);
}
template<class F> F load(const char* name) {return reinterpret_cast<F>(SDL_GL_GetProcAddress(name));}
int checks=0;
void check(bool value,const std::string& why) {if(!value)throw std::runtime_error(why);++checks;}
struct Frame {int w,h,kind;};
// Empty frames between dense ones, odd sizes, and a size used again later.
const Frame run[]={{320,240,1},{320,240,0},{320,240,2},{317,181,2},{317,181,0},{317,181,3},{64,3,2},{317,181,2},{320,240,1}};
void draw(const Frame& f) {
    glViewport(0,0,f.w,f.h);glDisable(GL_SCISSOR_TEST);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LEQUAL);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);glDisable(GL_FOG);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);glShadeModel(GL_FLAT);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,f.w,0,f.h,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    std::srand(unsigned(f.w*31+f.h+f.kind));
    const int count=f.kind==0?0:f.kind==1?1:150,top=f.kind==3?40:256;
    glBegin(GL_TRIANGLES);
    for(int i=0;i<count;++i) {
        glColor3ub(GLubyte(f.kind==1?255:std::rand()%top),GLubyte(f.kind==1?255:std::rand()%top),GLubyte(f.kind==1?255:std::rand()%top));
        for(int k=0;k<3;++k)
            if(f.kind==1)glVertex2f(k?float(f.w):3.f,k==2?float(f.h):2.f);
            else glVertex2f(float(std::rand()%(f.w+20)-10),float(std::rand()%(f.h+20)-10));
    }
    glEnd();glColor3ub(255,255,255);
}
using Pictures=std::vector<std::vector<unsigned char>>;
Pictures pictures(bool bloom,bool blur,Broken how,bool mask,AntiAliasing aa=AntiAliasing::smaa) {
    setenv("WOJ_SMAA_MASK",mask?"1":"0",1);broken=how;
    SceneTarget target(aa,query_caps(),bloom);
    check(target.effective()==aa,"the anti-aliasing mode is not available");
    Pictures result;
    for(const auto& f:run) {
        if(blur)check(target.prepare_motion(f.w,f.h),"failed to prepare the motion target");
        check(target.begin(f.w,f.h,blur),"failed to bind the scene target");
        draw(f);glDepthMask(f.kind%2?GL_TRUE:GL_FALSE);
        const int rect[]={0,0,f.w,f.h};
        target.finish(blur?rect:nullptr,rect);
        GLboolean depth_mask=GL_FALSE,colours[4];glGetBooleanv(GL_DEPTH_WRITEMASK,&depth_mask);glGetBooleanv(GL_COLOR_WRITEMASK,colours);
        GLint func=0,ref=-1,write=0,pass=0,bound=-1,program=-1,unit=0;
        glGetIntegerv(GL_STENCIL_FUNC,&func);glGetIntegerv(GL_STENCIL_REF,&ref);glGetIntegerv(GL_STENCIL_WRITEMASK,&write);
        glGetIntegerv(GL_STENCIL_PASS_DEPTH_PASS,&pass);glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&bound);
        glGetIntegerv(GL_CURRENT_PROGRAM,&program);glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
        check(!glIsEnabled(GL_STENCIL_TEST) && func==GL_ALWAYS && ref==0 && (write&0xff)==0xff && pass==GL_KEEP,"SMAA left its stencil state behind");
        check(depth_mask==(f.kind%2?GL_TRUE:GL_FALSE) && colours[0] && colours[1] && colours[2] && colours[3],"SMAA changed the write masks");
        check(bound==0 && program==0 && unit==GL_TEXTURE0,"SMAA left its framebuffer, program or texture unit bound");
        result.emplace_back(std::size_t(f.w)*f.h*3);
        glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,f.w,f.h,GL_RGB,GL_UNSIGNED_BYTE,result.back().data());
        check(glGetError()==GL_NO_ERROR,"OpenGL error");
    }
    broken=Broken::none;
    return result;
}
bool software=false;
void same(const std::string& what,const Pictures& a,const Pictures& b) {
    std::size_t differ=0;int most=0;
    for(std::size_t i=0;i<a.size();++i)for(std::size_t p=0;p<a[i].size();++p)
        if(const int d=std::abs(a[i][p]-b[i][p]))++differ,most=std::max(most,d);
    std::cout<<what<<": "<<differ<<" values differ, at most "<<most<<'\n';
    // Mesa's software renderer computes a few weights differently whenever a
    // stencil buffer is attached, masked or not (the first game's NATIVE-SMAA.md).
    check(software?differ<200 && most<=3:!differ,what+": the pictures differ");
}
}
// The game library loads OpenGL through this SDL call: the program's own
// definition comes first, so the check can refuse single functions.
extern "C" void* SDL_GL_GetProcAddress(const char* name) {
#ifdef _WIN32
    static const auto real=reinterpret_cast<void*(*)(const char*)>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("SDL2.dll"),"SDL_GL_GetProcAddress")));
#else
    static const auto real=reinterpret_cast<void*(*)(const char*)>(dlsym(RTLD_NEXT,"SDL_GL_GetProcAddress"));
#endif
    if(!std::strcmp(name,"glRenderbufferStorage") && real_storage)return reinterpret_cast<void*>(storage);
    if(!std::strcmp(name,"glCheckFramebufferStatus") && real_status)return reinterpret_cast<void*>(status);
    return real(name);
}
int main() try {
    if(SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE,8);
    auto* window=SDL_CreateWindow("Private SMAA check",0,0,320,240,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    while(glGetError()!=GL_NO_ERROR) {}
    const std::string renderer=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    software=renderer.find("llvmpipe")!=std::string::npos || renderer.find("softpipe")!=std::string::npos;
    attachment=load<PFNGLGETFRAMEBUFFERATTACHMENTPARAMETERIVPROC>("glGetFramebufferAttachmentParameteriv");
    real_storage=load<PFNGLRENDERBUFFERSTORAGEPROC>("glRenderbufferStorage");
    real_status=load<PFNGLCHECKFRAMEBUFFERSTATUSPROC>("glCheckFramebufferStatus");
    for(const bool blur:{false,true})for(const bool bloom:{false,true}) {
        const std::string mode=std::string(blur?"flight blur":"no blur")+(bloom?" and bloom":"");
        const auto mask=pictures(bloom,blur,Broken::none,true),full=pictures(bloom,blur,Broken::none,false);
        same("mask against the full weight pass, "+mode,mask,full);
        same("drawn again, "+mode,mask,pictures(bloom,blur,Broken::none,true));
        for(const auto how:{Broken::storage,Broken::target}) {
            refused=0;const auto lost=pictures(bloom,blur,how,true);
            check(refused>0,"the check refused nothing");
            same(std::string(how==Broken::storage?"no stencil storage, ":"stencil refused by the targets, ")+mode,full,lost);
        }
        if(!blur) {
            const auto off=pictures(true,false,Broken::none,true,AntiAliasing::off);
            check(mask[0]!=off[0],"SMAA smoothed nothing");
            check(std::all_of(mask[1].begin(),mask[1].end(),[](unsigned char c){return !c;}),"an empty frame kept something of the frame before");
        }
    }
    std::cout<<checks<<" SMAA checks passed on "<<renderer<<'\n';
    SDL_DestroyWindow(window);SDL_Quit();return 0;
} catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
