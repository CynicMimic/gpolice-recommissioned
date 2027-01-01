#pragma once
/* Final pass for the compatibility renderers which draw into the lower
 * left of the backbuffer. No FBO extension or CPU readback is required.
 * Include after SDL_opengl.h. The core renderer can blit its FBO directly. */
#include "fullscreen.h"
#include <stdio.h>

typedef struct {
    GLuint texture;
    int width, height;
    PFNGLUSEPROGRAMPROC use_program;
    int npot;
#ifdef _WIN32
    /* opengl32.dll exports OpenGL 1.1 only. */
    PFNGLACTIVETEXTUREPROC active_texture;
#endif
} GPBackbufferScale;

static inline int gp_texture_extent(int size, int npot) {
    if (npot) return size;
    int extent = 1;
    while (extent < size) extent *= 2;
    return extent;
}

/* The cache belongs to one GL context. Its texture dies with that context. */
static inline int gp_scale_backbuffer(GPBackbufferScale *cache, int w, int h, int dw, int dh) {
    if ((w == dw && h == dh) || w <= 0 || h <= 0 || dw < w || dh < h) return 1;
    SDL_Rect dst = gp_picture_rect(w, h, dw, dh);
    if (!cache->texture) {
        int major = 0;
        sscanf((const char *)glGetString(GL_VERSION), "%d", &major);
        cache->npot = major >= 2 || SDL_GL_ExtensionSupported("GL_ARB_texture_non_power_of_two");
        if (major >= 2) cache->use_program = (PFNGLUSEPROGRAMPROC)SDL_GL_GetProcAddress("glUseProgram");
#ifdef _WIN32
        cache->active_texture = (PFNGLACTIVETEXTUREPROC)SDL_GL_GetProcAddress("glActiveTexture");
#endif
        glGenTextures(1, &cache->texture);
        if (!cache->texture) return 0;
    }
    const int tw = gp_texture_extent(w, cache->npot), th = gp_texture_extent(h, cache->npot);
    glPushAttrib(GL_ENABLE_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT | GL_TRANSFORM_BIT |
                 GL_VIEWPORT_BIT | GL_COLOR_BUFFER_BIT | GL_PIXEL_MODE_BIT);
#ifdef _WIN32
    if (cache->active_texture) cache->active_texture(GL_TEXTURE0);
#else
    glActiveTexture(GL_TEXTURE0);
#endif
    glBindTexture(GL_TEXTURE_2D, cache->texture);
    if (tw != cache->width || th != cache->height) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, tw, th, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
        GLint width = 0, height = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
        if (width != tw || height != th) {
            glPopAttrib();
            return 0;
        }
        cache->width = tw;
        cache->height = th;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glReadBuffer(GL_BACK);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w, h);
    /* Repeat the last texels into padding on pre-NPOT hardware. */
    if (tw > w) glCopyTexSubImage2D(GL_TEXTURE_2D, 0, w, 0, w-1, 0, 1, h);
    if (th > h) glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, h, 0, h-1, w, 1);
    if (tw > w && th > h) glCopyTexSubImage2D(GL_TEXTURE_2D, 0, w, h, w-1, h-1, 1, 1);
    GLint program = 0;
    if (cache->use_program) {
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        if (program) cache->use_program(0);
    }
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_FOG);
    glDisable(GL_LIGHTING);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    if (dst.w != dw || dst.h != dh) {
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glViewport(dst.x, dst.y, dst.w, dst.h);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glMatrixMode(GL_TEXTURE); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    const float u = (float)w / tw, v = (float)h / th;
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(-1, -1);
    glTexCoord2f(u, 0); glVertex2f( 1, -1);
    glTexCoord2f(u, v); glVertex2f( 1,  1);
    glTexCoord2f(0, v); glVertex2f(-1,  1);
    glEnd();
    glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_TEXTURE); glPopMatrix();
    if (program) cache->use_program(program);
    glPopAttrib();
    return 1;
}
