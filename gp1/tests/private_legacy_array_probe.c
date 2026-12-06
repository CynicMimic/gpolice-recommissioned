#define _GNU_SOURCE
#include <SDL2/SDL_opengl.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void (*range_real)(GLenum,GLuint,GLuint,GLsizei,GLenum,const void*);
static void (*arrays_real)(GLenum,GLint,GLsizei);
static const GLubyte *(*string_real)(GLenum);
static const GLubyte *string_checked(GLenum name){if(name==GL_VENDOR&&getenv("GP_TEST_NVIDIA_VENDOR"))return (const GLubyte*)"NVIDIA Corporation";return string_real(name);}
static unsigned long calls,bad;static unsigned largest;
static void range_checked(GLenum mode,GLuint start,GLuint end,GLsizei count,GLenum type,const void *data){
 calls++;if(count>0&&(unsigned)count>largest)largest=count;
 if((mode!=GL_LINES&&mode!=GL_TRIANGLES)||start||count<=0||count>4092||end!=(GLuint)count-1||type!=GL_UNSIGNED_SHORT||count%(mode==GL_LINES?2:3))bad++;
 else {const GLushort *ix=data;for(int i=0;i<count;i++)if(ix[i]!=i){bad++;break;}}
 if(getenv("GP_TEST_DRAW_ARRAYS"))arrays_real(mode,0,count);else range_real(mode,start,end,count,type,data);
}
void *SDL_GL_GetProcAddress(const char *name){
 static void *(*real)(const char*);if(!real)real=dlsym(RTLD_NEXT,"SDL_GL_GetProcAddress");void *p=real(name);
 if(!strcmp(name,"glGetString")&&p){string_real=p;return string_checked;}
 if(!strcmp(name,"glDrawRangeElements")){
  if(getenv("GP_TEST_NO_RANGE"))return NULL;
  if(p){range_real=p;arrays_real=real("glDrawArrays");return range_checked;}
 }
 return p;
}
__attribute__((destructor)) static void report(void){fprintf(stderr,"[array-probe] calls=%lu largest=%u bad=%lu arrays=%d fallback=%d\n",calls,largest,bad,getenv("GP_TEST_DRAW_ARRAYS")!=NULL,getenv("GP_TEST_NO_RANGE")!=NULL);}
