/* Process-local verification input/capture shim. Only used with private game state. */
#define _GNU_SOURCE
#include <SDL.h>
#include <GL/gl.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static Uint8 keys[SDL_NUM_SCANCODES];static SDL_Window* win;static int fifo=-1,capture,focus;static FILE* frames;
SDL_Window* SDL_CreateWindow(const char*t,int x,int y,int w,int h,Uint32 f){SDL_Window*(*real)(const char*,int,int,int,int,Uint32)=dlsym(RTLD_NEXT,"SDL_CreateWindow");win=real(t,x,y,w,h,f|SDL_WINDOW_HIDDEN);return win;}
const Uint8* SDL_GetKeyboardState(int*n){if(n)*n=SDL_NUM_SCANCODES;return keys;}
int SDL_PollEvent(SDL_Event*e){
 int(*real)(SDL_Event*)=dlsym(RTLD_NEXT,"SDL_PollEvent");if(real(e))return 1;if(!e||!win)return 0;
 if(!focus){focus=1;memset(e,0,sizeof *e);e->type=SDL_WINDOWEVENT;e->window.windowID=SDL_GetWindowID(win);e->window.event=SDL_WINDOWEVENT_FOCUS_GAINED;SDL_PushEvent(e);return real(e);}
 if(fifo<0){const char*p=getenv("GP_TEST_INPUT");if(p)fifo=open(p,O_RDONLY|O_NONBLOCK);}
 int cmd[2];if(fifo<0||read(fifo,cmd,sizeof cmd)!=sizeof cmd)return 0;
 if(cmd[0]==-2){capture=cmd[1];return 0;}memset(e,0,sizeof *e);
 if(cmd[0]==-1){e->type=SDL_QUIT;return 1;}
 if(cmd[0]<0||cmd[0]>=SDL_NUM_SCANCODES)return 0;
 keys[cmd[0]]=cmd[1];e->type=cmd[1]?SDL_KEYDOWN:SDL_KEYUP;e->key.windowID=SDL_GetWindowID(win);e->key.state=cmd[1]?SDL_PRESSED:SDL_RELEASED;e->key.keysym.scancode=cmd[0];e->key.keysym.sym=SDL_GetKeyFromScancode(cmd[0]);e->key.timestamp=SDL_GetTicks();SDL_PushEvent(e);return real(e);
}
void SDL_GL_SwapWindow(SDL_Window*w){
 void(*real)(SDL_Window*)=dlsym(RTLD_NEXT,"SDL_GL_SwapWindow");
 if(capture){int x,y;SDL_GL_GetDrawableSize(w,&x,&y);unsigned char*p=malloc((size_t)x*y*3);GLint buf,pack;glGetIntegerv(GL_READ_BUFFER,&buf);glGetIntegerv(GL_PACK_ALIGNMENT,&pack);glReadBuffer(GL_BACK);glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,x,y,GL_RGB,GL_UNSIGNED_BYTE,p);glReadBuffer(buf);glPixelStorei(GL_PACK_ALIGNMENT,pack);char path[4096];snprintf(path,sizeof path,"%s/frame-%d.ppm",getenv("GP_TEST_OUTPUT"),capture);FILE*f=fopen(path,"wb");if(f){fprintf(f,"P6\n%d %d\n255\n",x,y);for(int j=y-1;j>=0;--j)fwrite(p+(size_t)j*x*3,3,x,f);fclose(f);}free(p);capture=0;}
 real(w);if(!frames){char path[4096];snprintf(path,sizeof path,"%s/presents.txt",getenv("GP_TEST_OUTPUT"));frames=fopen(path,"w");}struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);if(frames){fprintf(frames,"%.9f\n",t.tv_sec+t.tv_nsec*1e-9);fflush(frames);}
}
static SDL_bool relative;
int SDL_SetRelativeMouseMode(SDL_bool on){relative=on;return 0;}
SDL_bool SDL_GetRelativeMouseMode(void){return relative;}
