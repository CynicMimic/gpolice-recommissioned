/* Three-pass SMAA 1x. Shader and lookup tables are the official MIT-licensed
 * iryoku/smaa files in the top-level shared/smaa, which both games use
 * (commit 71c806a838bdd7d517df19192a20f0c61b3ca29d). The edge pass marks the
 * pixels it keeps in a stencil buffer of its own and the weight pass runs on
 * those alone: every other pixel's weight is the zero it was cleared to
 * (docs/NATIVE-SMAA.md#edge-mask). */
#include "native_smaa.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../shared/smaa_settings.h"
#include "../../../shared/smaa/AreaTex.h"
#include "../../../shared/smaa/SearchTex.h"
/* The string literal shared/embed-smaa.py generates from SMAA.hlsl. */
static const char gp_smaa_shader_source[] =
#include "../../../shared/smaa_shader.inc"
    ;

#ifndef GL_RG8
#define GL_RG8 0x822B
#define GL_RG 0x8227
#define GL_R8 0x8229
#define GL_RED 0x1903
#endif

#define FUNCTIONS(X) \
 X(GLuint,CreateShader,(GLenum)) X(void,ShaderSource,(GLuint,GLsizei,const GLchar *const *,const GLint *)) \
 X(void,CompileShader,(GLuint)) X(void,GetShaderiv,(GLuint,GLenum,GLint *)) \
 X(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei *,GLchar *)) X(void,DeleteShader,(GLuint)) \
 X(GLuint,CreateProgram,(void)) X(void,AttachShader,(GLuint,GLuint)) X(void,LinkProgram,(GLuint)) \
 X(void,GetProgramiv,(GLuint,GLenum,GLint *)) X(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei *,GLchar *)) \
 X(void,UseProgram,(GLuint)) X(void,DeleteProgram,(GLuint)) X(GLint,GetUniformLocation,(GLuint,const GLchar *)) \
 X(void,Uniform1i,(GLint,GLint)) X(void,Uniform4f,(GLint,GLfloat,GLfloat,GLfloat,GLfloat)) \
 X(void,GenVertexArrays,(GLsizei,GLuint *)) X(void,BindVertexArray,(GLuint)) X(void,DeleteVertexArrays,(GLsizei,const GLuint *)) \
 X(void,GenTextures,(GLsizei,GLuint *)) X(void,BindTexture,(GLenum,GLuint)) \
 X(void,TexImage2D,(GLenum,GLint,GLint,GLsizei,GLsizei,GLint,GLenum,GLenum,const void *)) \
 X(void,TexParameteri,(GLenum,GLenum,GLint)) X(void,DeleteTextures,(GLsizei,const GLuint *)) X(void,ActiveTexture,(GLenum)) \
 X(void,GenFramebuffers,(GLsizei,GLuint *)) X(void,BindFramebuffer,(GLenum,GLuint)) \
 X(void,FramebufferTexture2D,(GLenum,GLenum,GLenum,GLuint,GLint)) X(GLenum,CheckFramebufferStatus,(GLenum)) \
 X(void,DeleteFramebuffers,(GLsizei,const GLuint *)) X(void,Viewport,(GLint,GLint,GLsizei,GLsizei)) \
 X(void,ClearColor,(GLfloat,GLfloat,GLfloat,GLfloat)) X(void,Clear,(GLbitfield)) \
 X(void,Enable,(GLenum)) X(void,Disable,(GLenum)) X(void,DepthMask,(GLboolean)) X(void,DrawArrays,(GLenum,GLint,GLsizei)) \
 X(void,ColorMask,(GLboolean,GLboolean,GLboolean,GLboolean)) X(void,ClearStencil,(GLint)) X(void,StencilMask,(GLuint)) \
 X(void,StencilFunc,(GLenum,GLint,GLuint)) X(void,StencilOpSeparate,(GLenum,GLenum,GLenum,GLenum)) \
 X(void,GenRenderbuffers,(GLsizei,GLuint *)) X(void,BindRenderbuffer,(GLenum,GLuint)) \
 X(void,RenderbufferStorage,(GLenum,GLenum,GLsizei,GLsizei)) X(void,DeleteRenderbuffers,(GLsizei,const GLuint *)) \
 X(void,FramebufferRenderbuffer,(GLenum,GLenum,GLenum,GLuint)) \
 X(GLenum,GetError,(void))
#define DECLARE(ret,name,args) static ret (APIENTRY *p##name) args;
FUNCTIONS(DECLARE)
#undef DECLARE

/* glGetError at once, also while the render thread records: only for errors that
 * are handled here (the mask's fallback). pGetError stays the deferred check. */
static GLenum (APIENTRY *pGetErrorNow)(void);
/* The render thread (render_queue.inc) points this table at its recording
 * stubs while it owns the context, and back at the driver afterwards. */
void gp_smaa_dispatch(void *(*lookup)(const char *name)){
#define LOOKUP(ret,name,args) *(void **)(&p##name)=lookup("gl" #name);
    FUNCTIONS(LOOKUP)
#undef LOOKUP
    *(void **)(&pGetErrorNow)=lookup("glGetErrorNow");
}
typedef struct {GLuint texture,framebuffer;int width,height;} pass_target;
/* mask: the edge pass's stencil, shared by the edge and weight framebuffers and
 * by nothing else. full_pass: this driver refuses it, so the weight pass
 * covers the picture as it did before 1 January 2027 (the same pixels).
 * spare: the texture the smoothed picture is drawn into; each frame it changes
 * places with the scene's own colour texture (docs/NATIVE-SMAA.md#hud-last). */
static struct {GLuint program[3],vao,area,search,mask,spare;GLint metrics[3];pass_target target[2];int spare_width,spare_height,ready,full_pass;} s;
static int fail(char *error,size_t size,const char *message){if(size)snprintf(error,size,"%s",message);return 0;}
static GLuint compile(GLenum type,const char *const *parts,int count,char *error,size_t size){
    GLuint shader=pCreateShader(type);pShaderSource(shader,count,parts,NULL);pCompileShader(shader);
    GLint status=0;pGetShaderiv(shader,GL_COMPILE_STATUS,&status);
    if(!status){char log[1024]={0};pGetShaderInfoLog(shader,sizeof log,NULL,log);fail(error,size,log);pDeleteShader(shader);return 0;}
    return shader;
}
static GLuint program(const char *fragment,char *error,size_t size){
    const char *vertex[]={"#version 130\n",
      "out vec2 texcoord;void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);texcoord=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);}\n"};
    const char *prefix="#version 130\n#define SMAA_GLSL_3 1\n" SHARED_SMAA_SETTINGS "#define SMAA_RT_METRICS metrics\nuniform vec4 metrics;\nin vec2 texcoord;\n";
    const char *pieces[]={prefix,gp_smaa_shader_source,fragment};
    GLuint vs=compile(GL_VERTEX_SHADER,vertex,2,error,size),fs=compile(GL_FRAGMENT_SHADER,pieces,3,error,size);
    if(!vs||!fs){if(vs)pDeleteShader(vs);if(fs)pDeleteShader(fs);return 0;}
    GLuint result=pCreateProgram();pAttachShader(result,vs);pAttachShader(result,fs);pLinkProgram(result);
    pDeleteShader(vs);pDeleteShader(fs);GLint ok=0;pGetProgramiv(result,GL_LINK_STATUS,&ok);
    if(!ok){char log[1024]={0};pGetProgramInfoLog(result,sizeof log,NULL,log);fail(error,size,log);pDeleteProgram(result);return 0;}
    return result;
}
static int texture(GLuint *id,GLenum internal,int width,int height,GLenum format,const void *data,int linear){
    *id=0;pGenTextures(1,id);if(!*id)return 0;
    pBindTexture(GL_TEXTURE_2D,*id);
    pTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,linear?GL_LINEAR:GL_NEAREST);
    pTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,linear?GL_LINEAR:GL_NEAREST);
    pTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    pTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    pTexImage2D(GL_TEXTURE_2D,0,internal,width,height,0,format,GL_UNSIGNED_BYTE,data);
    return 1;
}
static void drop_target(pass_target *t){
    if(t->framebuffer)pDeleteFramebuffers(1,&t->framebuffer);
    if(t->texture)pDeleteTextures(1,&t->texture);
    memset(t,0,sizeof *t);
}
static int target(pass_target *t,int width,int height,int edge,char *error,size_t size){
    if(t->framebuffer&&t->width==width&&t->height==height)return 1;
    drop_target(t);
    if(!texture(&t->texture,edge?GL_RG8:GL_RGBA8,width,height,edge?GL_RG:GL_RGBA,NULL,1))
        return fail(error,size,"No texture name for SMAA target");
    pGenFramebuffers(1,&t->framebuffer);pBindFramebuffer(GL_FRAMEBUFFER,t->framebuffer);
    pFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t->texture,0);
    if(pCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){drop_target(t);return fail(error,size,"SMAA framebuffer incomplete");}
    t->width=width;t->height=height;return 1;
}
static void drop_mask(void){
    for(int i=0;i<2;i++)if(s.mask&&s.target[i].framebuffer){
        pBindFramebuffer(GL_FRAMEBUFFER,s.target[i].framebuffer);
        pFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,0);
    }
    if(s.mask)pDeleteRenderbuffers(1,&s.mask);
    s.mask=0;
}
/* One stencil buffer for the edge and weight passes. A driver that cannot back
 * it keeps the full weight pass; the picture is the same. */
static void make_mask(int width,int height){
    drop_mask();
    if(s.full_pass)return;
    const char *off=getenv("GP_SMAA_MASK"); // 0: the full weight pass, to compare or to test
    if(off&&!strcmp(off,"0")){s.full_pass=1;fprintf(stderr,"[smaa] The edge mask is off (GP_SMAA_MASK=0)\n");return;}
    (void)pGetError(); // an earlier error is reported as before, not taken for the mask's
    pGenRenderbuffers(1,&s.mask);pBindRenderbuffer(GL_RENDERBUFFER,s.mask);
    pRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,width,height);pBindRenderbuffer(GL_RENDERBUFFER,0);
    int complete=s.mask!=0;
    for(int i=0;i<2&&complete;i++){
        pBindFramebuffer(GL_FRAMEBUFFER,s.target[i].framebuffer);
        pFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,s.mask);
        complete=pCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
    }
    if(complete&&pGetErrorNow()==GL_NO_ERROR)return;
    drop_mask();s.full_pass=1;
    for(int i=0;i<8&&pGetErrorNow()!=GL_NO_ERROR;i++){}
    fprintf(stderr,"[smaa] No stencil buffer for the edge mask at %dx%d; blending weights are worked out for every pixel\n",width,height);
}
int gp_smaa_open(char *error,size_t size){
    if(s.ready)return fail(error,size,"SMAA already open");
#define LOAD(ret,name,args) do {*(void **)(&p##name)=SDL_GL_GetProcAddress("gl" #name);if(!p##name)return fail(error,size,"Required SMAA GL function missing: gl" #name);} while(0);
    FUNCTIONS(LOAD)
#undef LOAD
    pGetErrorNow=pGetError;
    static const char *fragment[]={
      "uniform sampler2D colorTex;out vec4 outColor;void main(){vec4 o[3];SMAAEdgeDetectionVS(texcoord,o);outColor=vec4(SMAAColorEdgeDetectionPS(texcoord,o,colorTex),0.0,0.0);}\n",
      "uniform sampler2D edgesTex;uniform sampler2D areaTex;uniform sampler2D searchTex;out vec4 outColor;void main(){vec2 p;vec4 o[3];SMAABlendingWeightCalculationVS(texcoord,p,o);outColor=SMAABlendingWeightCalculationPS(texcoord,p,o,edgesTex,areaTex,searchTex,vec4(0.0));}\n",
      "uniform sampler2D colorTex;uniform sampler2D blendTex;out vec4 outColor;void main(){vec4 o;SMAANeighborhoodBlendingVS(texcoord,o);outColor=SMAANeighborhoodBlendingPS(texcoord,o,colorTex,blendTex);}\n"};
    for(int i=0;i<3;i++)if(!(s.program[i]=program(fragment[i],error,size))){gp_smaa_close();return 0;}
    const char *samplers[3][3]={{"colorTex",NULL,NULL},{"edgesTex","areaTex","searchTex"},{"colorTex","blendTex",NULL}};
    for(int i=0;i<3;i++){
        pUseProgram(s.program[i]);s.metrics[i]=pGetUniformLocation(s.program[i],"metrics");
        for(int j=0;j<3 && samplers[i][j];j++)pUniform1i(pGetUniformLocation(s.program[i],samplers[i][j]),j);
    }
    pUseProgram(0);pGenVertexArrays(1,&s.vao);
    if(!texture(&s.area,GL_RG8,AREATEX_WIDTH,AREATEX_HEIGHT,GL_RG,areaTexBytes,1)||
       !texture(&s.search,GL_R8,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT,GL_RED,searchTexBytes,0)){
        gp_smaa_close();return fail(error,size,"No texture name for SMAA lookups");
    }
    if(pGetError()!=GL_NO_ERROR){gp_smaa_close();return fail(error,size,"SMAA lookup texture initialization failed");}
    s.ready=1;
    if(size)*error=0;
    return 1;
}
static void set_metrics(int i,int width,int height){
    pUseProgram(s.program[i]);pUniform4f(s.metrics[i],1.f/width,1.f/height,(float)width,(float)height);
}
int gp_smaa_apply(unsigned framebuffer,unsigned *colour,int width,int height,char *error,size_t size){
    if(!s.ready||!framebuffer||!colour||!*colour||width<=0||height<=0)return fail(error,size,"Invalid SMAA frame input");
    int resized=0,new_spare=0;
    for(int i=0;i<2;i++){
        if(s.target[i].width==width && s.target[i].height==height)continue;
        if(!target(&s.target[i],width,height,i==0,error,size))return 0;
        set_metrics(i,width,height);resized=1;
    }
    if(resized)make_mask(width,height);
    if(!s.spare||s.spare_width!=width||s.spare_height!=height){
        if(s.spare)pDeleteTextures(1,&s.spare);
        s.spare_width=s.spare_height=0;pActiveTexture(GL_TEXTURE0);
        if(!texture(&s.spare,GL_RGB8,width,height,GL_RGB,NULL,1))return fail(error,size,"No texture name for the smoothed picture");
        s.spare_width=width;s.spare_height=height;new_spare=1;set_metrics(2,width,height);
    }
    pDisable(GL_DEPTH_TEST);pDisable(GL_BLEND);pDisable(GL_CULL_FACE);pDisable(GL_STENCIL_TEST);
    pColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    pViewport(0,0,width,height);pBindVertexArray(s.vao);
    for(int i=0;i<3;i++){
        pBindFramebuffer(GL_FRAMEBUFFER,i<2?s.target[i].framebuffer:framebuffer);
        if(i==2){
            pDisable(GL_STENCIL_TEST);
            pFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,s.spare,0);
            if(new_spare&&pCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){
                pFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,*colour,0);
                pDeleteTextures(1,&s.spare);s.spare=0;pActiveTexture(GL_TEXTURE0);
                return fail(error,size,"SMAA framebuffer incomplete");
            }
        }
        // Edge detection discards fragments and the mask keeps the weight pass to the
        // ones that stay, so both start from zero. The last pass writes every pixel.
        if(i<2&&(i==0||s.mask)){
            pClearColor(0,0,0,0);
            if(i==0&&s.mask){
                // Depth and stencil share their storage: clearing both is the fast path.
                pDepthMask(GL_TRUE);pStencilMask(0xff);pClearStencil(0);
                pClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
                pEnable(GL_STENCIL_TEST);pStencilFunc(GL_ALWAYS,1,0xff);pStencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_REPLACE);
            }else pClear(GL_COLOR_BUFFER_BIT);
            if(i==1){pStencilFunc(GL_EQUAL,1,0xff);pStencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_KEEP);}
        }
        if(i==0)pDepthMask(GL_FALSE);
        pUseProgram(s.program[i]);
        const GLuint inputs[][3]={{*colour,0,0},{s.target[0].texture,s.area,s.search},{*colour,s.target[1].texture,0}};
        for(int j=0;j<3 && inputs[i][j];j++){
            pActiveTexture(GL_TEXTURE0+j);pBindTexture(GL_TEXTURE_2D,inputs[i][j]);
        }
        pDrawArrays(GL_TRIANGLES,0,3);
    }
    pActiveTexture(GL_TEXTURE0);
    if(s.mask)pStencilFunc(GL_ALWAYS,0,0xff); // the state other passes start from
    GLuint smoothed=s.spare;s.spare=*colour;*colour=smoothed;
    if(pGetError()!=GL_NO_ERROR)return fail(error,size,"SMAA OpenGL pass failed");
    if(size)*error=0;
    return 1;
}
void gp_smaa_close(void){
    if(s.mask&&pDeleteRenderbuffers)drop_mask();
    for(int i=0;i<2;i++)if(pDeleteFramebuffers&&pDeleteTextures)drop_target(&s.target[i]);
    for(int i=0;i<3;i++)if(s.program[i]&&pDeleteProgram)pDeleteProgram(s.program[i]);
    if(s.spare&&pDeleteTextures)pDeleteTextures(1,&s.spare);
    if(s.area&&pDeleteTextures)pDeleteTextures(1,&s.area);
    if(s.search&&pDeleteTextures)pDeleteTextures(1,&s.search);
    if(s.vao&&pDeleteVertexArrays)pDeleteVertexArrays(1,&s.vao);
    memset(&s,0,sizeof s);
}
