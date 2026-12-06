#include "frontend_blur.hpp"
#include "frontend_gl_state.hpp"
#include <SDL.h>
#include <SDL_opengl.h>
#include <algorithm>

namespace woj::frontend {
namespace {
using BlendEquation=void(APIENTRY*)(GLenum);
int power_of_two(int value) {int n=1;while(n<value)n*=2;return n;}
bool exact_texture_sizes() {
    const auto* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
    return version && version[0]>='2';
}
}
FlightExposure::~FlightExposure() {if(textures_[0])glDeleteTextures(2,textures_);}
bool FlightExposure::prepare(int w,int h) {
    if(w<=0 || h<=0)return false;
    if(w==width_ && h==height_)return true;
    const bool exact=exact_texture_sizes();
    const int tw=exact?w:power_of_two(w),th=exact?h:power_of_two(h);
    if(textures_[0] && tw==tw_ && th==th_) {width_=w;height_=h;return true;}
    GLint maximum=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maximum);
    if(tw>maximum || th>maximum)return false;
    FixedFunctionOverlay restore;
    if(!textures_[0])glGenTextures(2,textures_);
    for(auto texture:textures_) {
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,tw,th,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
        GLint allocated=0;glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&allocated);
        GLint allocated_height=0;glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&allocated_height);
        if(allocated!=tw || allocated_height!=th) {width_=height_=tw_=th_=0;return false;}
    }
    tw_=tw;th_=th;width_=w;height_=h;return true;
}
void FlightExposure::compose(Sample sample,int x,int y,int w,int h) {
    GLint buffer=0;glGetIntegerv(GL_DRAW_BUFFER,&buffer);
    auto store=[&](unsigned texture) {
        glBindTexture(GL_TEXTURE_2D,texture);
        glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,x,y,w,h);
    };
    if(sample==Sample::near || sample==Sample::highlights) {
        // Copying does not use the shader, texture matrix or blending.
        GLint binding=0,read=0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);glGetIntegerv(GL_READ_BUFFER,&read);
        glReadBuffer(GLenum(buffer));
        store(textures_[sample==Sample::near?0:1]);
        glBindTexture(GL_TEXTURE_2D,GLuint(binding));glReadBuffer(GLenum(read));
        return;
    }
    FixedFunctionOverlay restore;
    glReadBuffer(GLenum(buffer));
    glViewport(x,y,w,h);
    glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);glDisable(GL_FOG);glDisable(GL_LIGHTING);glDisable(GL_ALPHA_TEST);
    glDisable(GL_COLOR_LOGIC_OP);glDisable(GL_DITHER);glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    for(unsigned i=0;i<6;++i)glDisable(GL_CLIP_PLANE0+i);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);glEnable(GL_TEXTURE_2D);glEnable(GL_BLEND);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    if(auto equation=reinterpret_cast<BlendEquation>(SDL_GL_GetProcAddress("glBlendEquation")))equation(GL_FUNC_ADD);
    const float u=float(w)/tw_,v=float(h)/th_;
    auto layer=[&](unsigned texture,float weight) {
        glBindTexture(GL_TEXTURE_2D,texture);glColor4f(1,1,1,weight);
        glBegin(GL_QUADS);
        glTexCoord2f(0,0);glVertex2f(0,0);glTexCoord2f(u,0);glVertex2f(1,0);
        glTexCoord2f(u,v);glVertex2f(1,1);glTexCoord2f(0,v);glVertex2f(0,1);
        glEnd();
    };
    if(sample==Sample::middle) {
        // Bright exhaust survives the early end of the shutter. For each
        // channel, source and destination weights still sum to one.
        glBlendFunc(GL_SRC_COLOR,GL_ONE_MINUS_SRC_COLOR);layer(textures_[1],1);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);layer(textures_[0],.65f);
        store(textures_[0]);
    } else {
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);layer(textures_[0],.35f);
    }
}

Blur::~Blur() {glDeleteTextures(2,textures_);}
void Blur::reset() {pending_valid_=history_valid_=false;}
void Blur::composite(int x,int y,int w,int h,std::uint64_t field,bool enabled,bool shock) {
    if(!enabled || w<=0 || h<=0) {reset();return;}
    FixedFunctionOverlay restore;
    if(x_!=x || y_!=y) {reset();x_=x;y_=y;}
    if(width_!=w || height_!=h || !textures_[0]) {
        reset();GLint maximum=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maximum);
        if(w>maximum || h>maximum)return;
        const bool exact=exact_texture_sizes();
        texture_width_=exact?w:power_of_two(w);texture_height_=exact?h:power_of_two(h);
        if(texture_width_>maximum || texture_height_>maximum)return;
        width_=w;height_=h;
        if(!textures_[0])glGenTextures(2,textures_);
        for(auto texture:textures_) {
            glBindTexture(GL_TEXTURE_2D,texture);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,texture_width_,texture_height_,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
        }
    }
    const bool new_field=!pending_valid_ || field!=field_;
    if(pending_valid_ && field!=field_) {
        if(field>field_) {std::swap(history_,pending_);history_valid_=true;}
        else reset();
    }
    if(history_valid_) {
        glViewport(x,y,w,h);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);
        glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_FOG);
        glDisable(GL_COLOR_LOGIC_OP);glDisable(GL_DITHER);glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        for(unsigned i=0;i<6;++i)glDisable(GL_CLIP_PLANE0+i);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,textures_[history_]);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,shock?GL_ONE_MINUS_SRC_ALPHA:GL_ONE);
        if(auto equation=reinterpret_cast<BlendEquation>(SDL_GL_GetProcAddress("glBlendEquation")))equation(GL_FUNC_ADD);
        glColor4f(1,1,1,shock?.5f:.25f);
        const float u=float(w)/texture_width_,v=float(h)/texture_height_;
        glBegin(GL_QUADS);
        glTexCoord2f(0,0);glVertex2f(0,0);glTexCoord2f(u,0);glVertex2f(1,0);
        glTexCoord2f(u,v);glVertex2f(1,1);glTexCoord2f(0,v);glVertex2f(0,1);glEnd();
    }
    if(new_field) {
        GLint draw_buffer=0;glGetIntegerv(GL_DRAW_BUFFER,&draw_buffer);glReadBuffer(GLenum(draw_buffer));
        glBindTexture(GL_TEXTURE_2D,textures_[pending_]);
        glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,x,y,w,h);
        field_=field;pending_valid_=true;
    }
}
}
