/* SMAA on small pictures (docs/NATIVE-SMAA.md#checks): the edges are smoothed, the
 * edge mask changes no pixel, and a driver without the mask's stencil buffer
 * draws the same picture through the full weight pass. */
#ifndef _WIN32
#define GL_GLEXT_PROTOTYPES
#endif
#include "../src/render/native_smaa.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
/* opengl32.dll exports OpenGL 1.1 alone, and getenv does not see SDL_setenv there. */
#define LATE(type,name) ((type)SDL_GL_GetProcAddress(#name))
#define glRenderbufferStorage LATE(PFNGLRENDERBUFFERSTORAGEPROC,glRenderbufferStorage)
#define glGetFramebufferAttachmentParameteriv LATE(PFNGLGETFRAMEBUFFERATTACHMENTPARAMETERIVPROC,glGetFramebufferAttachmentParameteriv)
#define glCheckFramebufferStatus LATE(PFNGLCHECKFRAMEBUFFERSTATUSPROC,glCheckFramebufferStatus)
#define glGenRenderbuffers LATE(PFNGLGENRENDERBUFFERSPROC,glGenRenderbuffers)
#define glBindRenderbuffer LATE(PFNGLBINDRENDERBUFFERPROC,glBindRenderbuffer)
#define glDeleteRenderbuffers LATE(PFNGLDELETERENDERBUFFERSPROC,glDeleteRenderbuffers)
#define glGenFramebuffers LATE(PFNGLGENFRAMEBUFFERSPROC,glGenFramebuffers)
#define glBindFramebuffer LATE(PFNGLBINDFRAMEBUFFERPROC,glBindFramebuffer)
#define glDeleteFramebuffers LATE(PFNGLDELETEFRAMEBUFFERSPROC,glDeleteFramebuffers)
#define glFramebufferTexture2D LATE(PFNGLFRAMEBUFFERTEXTURE2DPROC,glFramebufferTexture2D)
#define glFramebufferRenderbuffer LATE(PFNGLFRAMEBUFFERRENDERBUFFERPROC,glFramebufferRenderbuffer)
#define SDL_setenv(name,value,overwrite) _putenv_s(name,value)
static int next_random(unsigned *s){*s=*s*1664525u+1013904223u;return (int)(*s>>1);}
#define rand_r next_random
#endif

enum {NONE,NO_STORAGE,NO_STENCIL_TARGET,NO_PICTURE_TARGET};
static int broken,software;
static unsigned scene; /* the framebuffer the caller draws in */
static void APIENTRY storage(GLenum target,GLenum format,GLsizei w,GLsizei h){
    glRenderbufferStorage(target,broken==NO_STORAGE?GL_RGB:format,broken==NO_STORAGE?-1:w,h); /* a real OpenGL error */
}
static GLenum APIENTRY status(GLenum target){
    GLint bound=0,stencil=0;glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&bound);
    glGetFramebufferAttachmentParameteriv(target,GL_STENCIL_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,&stencil);
    if(broken==NO_STENCIL_TARGET&&stencil!=GL_NONE&&(unsigned)bound!=scene)return GL_FRAMEBUFFER_UNSUPPORTED;
    if(broken==NO_PICTURE_TARGET&&(unsigned)bound==scene)return GL_FRAMEBUFFER_UNSUPPORTED;
    return glCheckFramebufferStatus(target);
}
static void *lookup(const char *name){
    if(!strcmp(name,"glRenderbufferStorage"))return (void *)storage;
    if(!strcmp(name,"glCheckFramebufferStatus"))return (void *)status;
    if(!strcmp(name,"glGetErrorNow"))name="glGetError";
    return SDL_GL_GetProcAddress(name);
}
typedef struct {int width,height,kind;} picture_spec;
static unsigned char *picture(picture_spec p){
    unsigned char *d=calloc((size_t)p.width*p.height,3);assert(d);
    unsigned seed=(unsigned)(p.width*31+p.height+p.kind);
    if(p.kind==1)for(int y=0;y<p.height;y++)for(int x=0;x<p.width;x++)memset(d+3*((size_t)y*p.width+x),x>=y?255:0,3);
    if(p.kind>1)for(int b=0;b<200;b++){ /* boxes, slanted boxes and shallow slopes over each other */
        int x=rand_r(&seed)%p.width,y=rand_r(&seed)%p.height,w=1+rand_r(&seed)%40,h=1+rand_r(&seed)%40,s=rand_r(&seed)%3;
        unsigned colour=(unsigned)rand_r(&seed);
        for(int j=0;j<h&&y+j<p.height;j++)for(int i=0;i<w;i++){
            int at=x+i+(s==1?j:s==2?j/3:0);
            if(at<p.width)for(int c=0;c<3;c++)d[3*((size_t)(y+j)*p.width+at)+c]=(unsigned char)(colour>>(8*c)&(p.kind==3?31:255));
        }
    }
    return d;
}
static int smooth(picture_spec p,unsigned char *out,char *error,size_t size){
    unsigned char *in=picture(p);GLuint colour,depth;
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_PACK_ALIGNMENT,1);
    glGenTextures(1,&colour);glBindTexture(GL_TEXTURE_2D,colour);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,p.width,p.height,0,GL_RGB,GL_UNSIGNED_BYTE,in);
    glGenRenderbuffers(1,&depth);glBindRenderbuffer(GL_RENDERBUFFER,depth);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,p.width,p.height);
    glGenFramebuffers(1,&scene);glBindFramebuffer(GL_FRAMEBUFFER,scene);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,colour,0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,depth);
    /* The caller's own stencil must survive the pass. */
    glClearStencil(77);glClear(GL_STENCIL_BUFFER_BIT);
    const unsigned before=colour;
    int ok=gp_smaa_apply(scene,&colour,p.width,p.height,error,size);
    assert(ok?colour!=before:colour==before);
    GLint attached=0,depth_name=0,bound=0;glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&bound);assert((unsigned)bound==scene);
    glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,&attached);
    glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_STENCIL_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,&depth_name);
    assert((unsigned)attached==colour&&(unsigned)depth_name==depth);
    assert(!glIsEnabled(GL_STENCIL_TEST)&&!glIsEnabled(GL_DEPTH_TEST)&&!glIsEnabled(GL_BLEND));
    unsigned char stencil=0;glReadPixels(p.width/2,p.height/2,1,1,GL_STENCIL_INDEX,GL_UNSIGNED_BYTE,&stencil);assert(stencil==77);
    glReadPixels(0,0,p.width,p.height,GL_RGB,GL_UNSIGNED_BYTE,out);
    if(!ok)assert(!memcmp(in,out,(size_t)p.width*p.height*3)); /* a failed pass leaves the picture as it was */
    glDeleteFramebuffers(1,&scene);glDeleteTextures(1,&colour);glDeleteRenderbuffers(1,&depth);free(in);
    assert(glGetError()==GL_NO_ERROR);
    return ok;
}
/* Empty pictures between dense ones, odd sizes, a size used again later. */
static const picture_spec run[]={{64,64,1},{64,64,0},{64,64,2},{641,359,2},{641,359,0},{641,359,3},{1,1,2},{3,601,2},{641,359,2},{1023,767,3},{64,64,1}};
enum {RUNS=sizeof run/sizeof *run};
static void open_smaa(int mode){
    char error[1024];
    SDL_setenv("GP_SMAA_MASK","1",1);broken=mode;
    if(!gp_smaa_open(error,sizeof error)){fprintf(stderr,"%s\n",error);assert(0);}
    gp_smaa_dispatch(lookup);
}
static void pictures(unsigned char *out[RUNS]){
    char error[1024];
    for(int i=0;i<RUNS;i++){
        out[i]=malloc((size_t)run[i].width*run[i].height*3);assert(out[i]);
        if(!smooth(run[i],out[i],error,sizeof error)){fprintf(stderr,"%s\n",error);assert(0);}
    }
    gp_smaa_close();
}
static void same(const char *what,unsigned char *a[RUNS],unsigned char *b[RUNS]){
    size_t differ=0;int most=0;
    for(int i=0;i<RUNS;i++)for(size_t p=0;p<(size_t)run[i].width*run[i].height*3;p++){
        int d=abs(a[i][p]-b[i][p]);if(d){differ++;if(d>most)most=d;}
    }
    printf("%s: %zu values differ, at most %d\n",what,differ,most);
    /* Mesa's software renderer computes a few weights differently whenever a
     * stencil buffer is attached, masked or not (docs/NATIVE-SMAA.md#edge-mask). */
    if(software)assert(most<=3&&differ<200);else assert(!differ);
}
int main(void){
    if(SDL_Init(SDL_INIT_VIDEO))return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_Window *window=SDL_CreateWindow("SMAA pixel test",0,0,64,64,SDL_WINDOW_HIDDEN|SDL_WINDOW_OPENGL);
    if(!window){SDL_Quit();return 77;}
    SDL_GLContext context=SDL_GL_CreateContext(window);
    if(!context){fprintf(stderr,"GL context: %s\n",SDL_GetError());return 1;}
    const char *renderer=(const char *)glGetString(GL_RENDERER);
    software=strstr(renderer,"llvmpipe")||strstr(renderer,"softpipe");
    unsigned char *mask[RUNS],*full[RUNS],*storage_lost[RUNS],*target_lost[RUNS],*again[RUNS];
    open_smaa(NONE);pictures(mask);
    unsigned char *in=picture(run[0]);unsigned changed=0,partial=0;
    for(int i=0;i<64*64;i++){changed+=mask[0][3*i]!=in[3*i];partial+=mask[0][3*i]>0&&mask[0][3*i]<255;}
    assert(changed>0&&partial>0);
    for(int i=0;i<64*64*3;i++)assert(!mask[1][i]); /* nothing left over from the picture before */
    open_smaa(NONE);SDL_setenv("GP_SMAA_MASK","0",1);pictures(full);
    open_smaa(NO_STORAGE);pictures(storage_lost);
    open_smaa(NO_STENCIL_TARGET);pictures(target_lost);
    same("mask against the full weight pass",mask,full);
    same("no stencil storage",full,storage_lost);
    same("stencil refused by the targets",full,target_lost);
    char error[1024];unsigned char *out=malloc(64*64*3);
    open_smaa(NO_PICTURE_TARGET);assert(!smooth(run[0],out,error,sizeof error)&&strstr(error,"incomplete"));
    broken=NONE;assert(smooth(run[0],out,error,sizeof error)&&!memcmp(out,mask[0],64*64*3)); /* and it recovers */
    gp_smaa_close();
    open_smaa(NONE);pictures(again);same("opened again",mask,again);
    printf("Official SMAA 1x: changed=%u partial=%u renderer=%s\n",changed,partial,renderer);
    for(int i=0;i<RUNS;i++){free(mask[i]);free(full[i]);free(storage_lost[i]);free(target_lost[i]);free(again[i]);}
    free(in);free(out);SDL_GL_DeleteContext(context);SDL_DestroyWindow(window);SDL_Quit();return 0;
}
