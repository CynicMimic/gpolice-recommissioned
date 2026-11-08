#include "../src/render/native_smaa.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(void){
    if(SDL_Init(SDL_INIT_VIDEO))return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_Window *window=SDL_CreateWindow("SMAA pixel test",0,0,64,64,SDL_WINDOW_HIDDEN|SDL_WINDOW_OPENGL);
    if(!window){SDL_Quit();return 77;}
    SDL_GLContext context=SDL_GL_CreateContext(window);
    if(!context){fprintf(stderr,"GL context: %s\n",SDL_GetError());return 1;}
    unsigned char pixels[64*64*3],output[64*64*3];
    for(int y=0;y<64;y++)for(int x=0;x<64;x++)for(int c=0;c<3;c++)
        pixels[(y*64+x)*3+c]=x>=y?255:0;
    GLuint source=0;glGenTextures(1,&source);glBindTexture(GL_TEXTURE_2D,source);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,64,64,0,GL_RGB,GL_UNSIGNED_BYTE,pixels);
    char error[1024];assert(gp_smaa_open(error,sizeof error));
    unsigned framebuffer=0;assert(gp_smaa_apply(source,64,64,&framebuffer,error,sizeof error));
    void (APIENTRY *bind)(GLenum,GLuint)=SDL_GL_GetProcAddress("glBindFramebuffer");assert(bind);
    bind(GL_FRAMEBUFFER,framebuffer);glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,64,64,GL_RGB,GL_UNSIGNED_BYTE,output);
    assert(glGetError()==GL_NO_ERROR);
    unsigned changed=0,partial=0;
    for(unsigned i=0;i<sizeof pixels;i+=3){
        if(output[i]!=pixels[i])changed++;
        if(output[i]>0&&output[i]<255)partial++;
    }
    assert(changed>0 && partial>0);
    printf("Official SMAA 1x: changed=%u partial=%u renderer=%s\n",changed,partial,glGetString(GL_RENDERER));
    gp_smaa_close();glDeleteTextures(1,&source);SDL_GL_DeleteContext(context);SDL_DestroyWindow(window);SDL_Quit();return 0;
}
