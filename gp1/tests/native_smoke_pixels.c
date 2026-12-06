#include "native_render.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int W=320,H=240;
static uint32_t textures[2];
static const uint32_t ix[6]={0,1,2,0,2,3};
static const uint8_t fog[3]={15,24,35};
static void quad(float x,float y,float w,float h,float z,float slope,unsigned tex,
    gp_render_blend_mode blend,int test,int write,unsigned red,unsigned green,unsigned blue,unsigned alpha){
    gp_render_vertex v[4]={{x,y,z,1,0,0,{red,green,blue,alpha}},
        {x+w,y,z+slope,.75,1,0,{red,green,blue,alpha}},
        {x+w,y+h,z+slope,.75,1,1,{red,green,blue,alpha}},
        {x,y+h,z,1,0,1,{red,green,blue,alpha}}};
    gp_render_material m={.blend=blend,.depth_test=test,.depth_write=write,.cutout=tex&&blend==GP_BLEND_ONE_ONE};
    assert(gp_render_draw_material(&m,tex,v,4,ix,6,.85f,fog));
}
static void frame(unsigned scenario,int enabled){
    for(unsigned i=0;i<2;i++)assert(gp_render_texture_diffuse_smoke(textures[i],enabled));
    const float background[3]={.21,.35,.13};assert(gp_render_begin(GP_RENDER_GAME,W,H,background));
    /* Opaque sample edges, depth slopes and prior AA colour without depth. */
    quad(W*.22f,H*.13f,W*.48f,H*.65f,.4f,scenario%2?.17f:0,0,GP_BLEND_OFF,1,1,110,30,70,255);
    gp_render_vertex line[2]={{13.2f,20.7f,.1f,1,0,0,{255,130,210,255}},
        {W-17.6f,H-5.2f,.1f,1,0,0,{250,230,20,255}}};
    gp_render_material lm={.blend=GP_BLEND_ALPHA};assert(gp_render_lines_material(&lm,line,2));
    unsigned layers=scenario==8?2500:scenario==9?150:18;
    for(unsigned i=0;i<layers;i++){
        float x=11.3f+i%5*5.1f,y=17.2f+i%7*4.3f;
        gp_render_blend_mode blend=scenario==2?GP_BLEND_ONE_ONE:scenario==3?GP_BLEND_ALPHA_ONE:
            scenario==4?(gp_render_blend_mode)(1+i%3):GP_BLEND_ALPHA;
        if(scenario==5){x=-W*.2f;y=-H*.3f;}
        quad(x,y,W*.82f,H*.72f,scenario==6?.35f:.3f,scenario==6?.3f:0,
            textures[i%2],blend,scenario!=7,0,80+i%3*60,160-i%5*25,80+i%6*20,15+i%6*24);
        /* A later opaque draw and unclassified additive light split the group.
         * Sorting all particles to end-of-frame would fail these pixels. */
        if(i==7){
            quad(W*.4f,H*.4f,W*.3f,H*.3f,.6f,0,0,GP_BLEND_OFF,1,1,18,29,240,255);
            quad(W*.2f,H*.5f,W*.3f,H*.2f,.1f,0,0,GP_BLEND_ALPHA_ONE,0,0,240,30,12,80);
        }
    }
    if(scenario==10){uint8_t rgba[4];assert(gp_render_debug_color_at(W*.5f,H*.5f,rgba));}
    /* Cockpit/HUD ordering must survive the group composite. */
    quad(W*.5f,H*.7f,W*.3f,H*.2f,.95f,0,0,GP_BLEND_ALPHA,0,0,20,210,85,220);
    assert(gp_render_end());
}
static void benchmark(void){
    void (APIENTRY *gen)(GLsizei,GLuint*)=SDL_GL_GetProcAddress("glGenQueries");
    void (APIENTRY *begin)(GLenum,GLuint)=SDL_GL_GetProcAddress("glBeginQuery");
    void (APIENTRY *end)(GLenum)=SDL_GL_GetProcAddress("glEndQuery");
    void (APIENTRY *get)(GLuint,GLenum,GLuint64*)=SDL_GL_GetProcAddress("glGetQueryObjectui64v");
    void (APIENTRY *del)(GLsizei,const GLuint*)=SDL_GL_GetProcAddress("glDeleteQueries");
    GLuint query;gen(1,&query);
    for(unsigned pass=0;pass<4;pass++){
        int enabled=pass==1||pass==2;
        double sum=0;
        for(unsigned j=0;j<14;j++){
            for(unsigned i=0;i<2;i++)assert(gp_render_texture_diffuse_smoke(textures[i],enabled));
            begin(GL_TIME_ELAPSED,query);
            const float clear[3]={.2,.3,.4};assert(gp_render_begin(GP_RENDER_GAME,W,H,clear));
            for(unsigned i=0;i<64;i++)quad(0,0,W,H,.3f,0,textures[i%2],GP_BLEND_ALPHA,1,0,140,150,170,30);
            assert(gp_render_end());end(GL_TIME_ELAPSED);
            GLuint64 ns=0;get(query,GL_QUERY_RESULT,&ns);if(j>=4)sum+=ns/1000000.;
        }
        printf("BENCH enabled=%d GPU whole_frame_ms=%.6f layers=64 dimensions=%dx%d\n",enabled,sum/10,W,H);fflush(stdout);
    }
    del(1,&query);
}
int main(int argc,char **argv){
    assert(!setenv("GP_RENDER_SMOKE","1",1));
    int smaa=argc>1&&!strcmp(argv[1],"smaa");unsigned samples=argc>1&&!smaa?atoi(argv[1]):0;
    int bench=argc>2&&!strcmp(argv[2],"benchmark");if(bench){W=3200;H=2000;}
    assert(!SDL_Init(SDL_INIT_VIDEO));
    gp_render_options o={.msaa=samples,.smaa=smaa,.filter=GP_RENDER_NEAREST,.anisotropy=1};
    assert(gp_render_configure(&o)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("private smoke fixture",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));
    unsigned char tex[16*16*4];
    for(unsigned k=0;k<2;k++){
        for(unsigned y=0;y<16;y++)for(unsigned x=0;x<16;x++){
            unsigned p=(y*16+x)*4;tex[p]=25+x*10;tex[p+1]=50+y*8;tex[p+2]=190-k*60;
            float d=hypotf(x-7.5f,y-7.5f);tex[p+3]=d>7.0f?0:(unsigned char)((1-d/9.f)*255);
        }
        textures[k]=gp_render_texture_rgba(16,16,tex,sizeof tex,1);assert(textures[k]);
    }
    if(bench)benchmark();
    else{
        size_t bytes=(size_t)W*H*3;unsigned char *a=malloc(bytes),*b=malloc(bytes);assert(a&&b);
        unsigned cases=0;unsigned maxdiff=0;size_t differences=0;
        for(unsigned flags=0;flags<1;flags++)for(unsigned c=0;c<11;c++){
            (void)flags;frame(c,0);assert(gp_render_read_rgb(a,bytes));
            frame(c,1);assert(gp_render_read_rgb(b,bytes));
            unsigned max=0;size_t diff=0;
            for(size_t i=0;i<bytes;i++){unsigned d=abs((int)a[i]-b[i]);if(d){diff++;if(d>max)max=d;}}
            printf("CASE %u differences=%zu max=%u\n",c,diff,max);fflush(stdout);
            if(max>maxdiff)maxdiff=max;differences+=diff;cases++;
        }
        gp_render_info info;assert(gp_render_get_info(&info));
        printf("RESULT AA=%s samples=%u cases=%u differing_channels=%zu max_error=%u smoke_runs=%llu smoke_draws=%llu edge_replays=%llu GPU=%s\n",
            smaa?"smaa":"msaa/off",info.samples,cases,differences,maxdiff,
            (unsigned long long)info.smoke_runs,(unsigned long long)info.smoke_draws,(unsigned long long)info.smoke_edge_replays,info.renderer);fflush(stdout);
        assert(info.smoke_runs&&info.smoke_draws&&maxdiff==0);
        /* Updating pixels revokes the previous smoke classification. */
        assert(gp_render_texture_update_rgba(textures[0],16,16,tex,sizeof tex));
        uint64_t runs=info.smoke_runs;
        const float clear[3]={.2,.3,.4};
        assert(gp_render_begin(GP_RENDER_GAME,W,H,clear));
        quad(0,0,W,H,.3,0,textures[0],GP_BLEND_ALPHA,1,0,200,200,200,80);
        assert(gp_render_end()&&gp_render_get_info(&info)&&info.smoke_runs==runs);
        assert(gp_render_texture_diffuse_smoke(textures[0],1));
        assert(gp_render_begin(GP_RENDER_FRONTEND,W,H,clear));
        quad(0,0,W,H,.3,0,textures[0],GP_BLEND_ALPHA,0,0,200,200,200,80);
        assert(gp_render_end()&&gp_render_get_info(&info)&&info.smoke_runs==runs);
        /* A real drawable resize must replace the single-sample attachments. */
        W=384;H=256;SDL_SetWindowSize(window,W,H);SDL_PumpEvents();
        bytes=(size_t)W*H*3;a=realloc(a,bytes);b=realloc(b,bytes);assert(a&&b);
        frame(6,0);assert(gp_render_read_rgb(a,bytes));
        frame(6,1);assert(gp_render_read_rgb(b,bytes)&&!memcmp(a,b,bytes));
        puts("LIFETIME texture_update_revokes=pass frontend_bypass=pass resize_pixels=exact");
        free(a);free(b);
    }
    for(unsigned i=0;i<2;i++)assert(gp_render_texture_release(textures[i]));
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
