#include "platform/gl_proc.hpp"
#pragma once
#include <SDL.h>
#include <SDL_opengl.h>

namespace woj::frontend {
using ActiveTexture=void(APIENTRY*)(GLenum);
using UseProgram=void(APIENTRY*)(GLuint);
// Draw on the window even when interrupted world setup has an offscreen draw
// target bound. Preserve its FBO independently from the fixed-function state.
struct WindowTarget {
    using Bind=void (APIENTRY*)(GLenum,GLuint);
    Bind bind=nullptr;
    GLenum target=GL_DRAW_FRAMEBUFFER;
    GLint previous=0,read=0;
    explicit WindowTarget(bool also_read=false) {
        const auto* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
        if((version && version[0]>='3') || SDL_GL_ExtensionSupported("GL_ARB_framebuffer_object")) {
            bind=reinterpret_cast<Bind>(SDL_GL_GetProcAddress("glBindFramebuffer"));
            if(bind) {
                glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&previous);
                if(also_read)glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
                if(read)bind(GL_READ_FRAMEBUFFER,0);
            }
        } else if(SDL_GL_ExtensionSupported("GL_EXT_framebuffer_object")) {
            bind=reinterpret_cast<Bind>(SDL_GL_GetProcAddress("glBindFramebufferEXT"));
            target=GL_FRAMEBUFFER_EXT;
            if(bind)glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT,&previous);
        }
        if(bind && previous)bind(target,0);
    }
    ~WindowTarget() {
        if(previous)bind(target,GLuint(previous));
        if(read)bind(GL_READ_FRAMEBUFFER,GLuint(read));
    }
};
struct FixedFunctionOverlay {
    ActiveTexture active=reinterpret_cast<ActiveTexture>(gp::gl_proc("glActiveTexture"));
    UseProgram use_program=reinterpret_cast<UseProgram>(gp::gl_proc("glUseProgram"));
    GLint active_unit=GL_TEXTURE0,program=0,matrix_mode=GL_MODELVIEW;
    FixedFunctionOverlay() {
        glGetIntegerv(GL_MATRIX_MODE,&matrix_mode);
        if(active)glGetIntegerv(GL_ACTIVE_TEXTURE,&active_unit);
        // glUseProgram can have a driver entry point even in a GL1.4 context.
        const char* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
        if(!version || version[0]<'2')use_program=nullptr;
        if(use_program) {glGetIntegerv(GL_CURRENT_PROGRAM,&program);use_program(0);}
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        GLint units=1;if(active)glGetIntegerv(GL_MAX_TEXTURE_UNITS,&units);
        for(GLint i=units-1;i>=0;--i) {
            if(active)active(GL_TEXTURE0+i);
            glDisable(GL_TEXTURE_1D);glDisable(GL_TEXTURE_2D);glDisable(GL_TEXTURE_3D);glDisable(GL_TEXTURE_CUBE_MAP);
            glDisable(GL_TEXTURE_GEN_S);glDisable(GL_TEXTURE_GEN_T);glDisable(GL_TEXTURE_GEN_R);glDisable(GL_TEXTURE_GEN_Q);
        }
        glMatrixMode(GL_TEXTURE);glPushMatrix();glLoadIdentity();
        glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,1,0,1,-1,1);
        glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    }
    ~FixedFunctionOverlay() {
        glMatrixMode(GL_MODELVIEW);glPopMatrix();
        glMatrixMode(GL_PROJECTION);glPopMatrix();
        glMatrixMode(GL_TEXTURE);glPopMatrix();
        glPopAttrib();glMatrixMode(matrix_mode);
        if(active)active(active_unit);
        if(use_program)use_program(program);
    }
};
} // namespace woj::frontend
