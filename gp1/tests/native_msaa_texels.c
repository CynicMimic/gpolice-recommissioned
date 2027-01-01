/* MSAA's smooth texel borders and cutout outlines (docs/NATIVE-MSAA.md#texel-edges),
 * and the frame that nobody sees (#unseen). One turned quad, 8 x 8 texels drawn
 * about nine pixels wide, from the left half of a texture whose right half is
 * blue. With the smooth borders on, blue may only be the share that a whole
 * pixel at the edge can take: 22 % with four samples, half with two. */
#include "../src/render/native_render.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define setenv(name,value,overwrite) _putenv_s(name,value)
#endif
enum {N=128};
typedef uint8_t picture[N*N*3];
static const float black[]={0,0,0};
static void quad(uint32_t texture,int cutout,int blend,float turn){
    static const uint32_t indices[]={0,1,2,0,2,3};static const uint8_t no_fog[3]={0,0,0};
    static const float corner[4][2]={{-1,-1},{1,-1},{1,1},{-1,1}};
    gp_render_vertex v[4]={0};
    for(int i=0;i<4;i++){
        const float x=37*corner[i][0],y=37*corner[i][1],c=cosf(turn),s=sinf(turn);
        v[i]=(gp_render_vertex){64+x*c-y*s,64+x*s+y*c,.2f,1,.25f+.25f*corner[i][0],.5f+.5f*corner[i][1],{255,255,255,255}};
    }
    gp_render_material m={.blend=blend,.depth_test=1,.depth_write=1,.cutout=cutout};
    assert(gp_render_draw_material(&m,texture,v,4,indices,6,1,no_fog));
}
static void draw(picture p,uint32_t texture,int cutout,int blend,float turn){
    assert(gp_render_begin(GP_RENDER_GAME,N,N,black));quad(texture,cutout,blend,turn);
    assert(gp_render_end());assert(gp_render_read_rgb(p,sizeof(picture)));gp_render_present();
}
/* Mixtures of red and green: a texel border. Of one of them and black: an outline. */
/* bleed: the pixels that show more than `most` of blue, the art beside the polygon's own. */
static unsigned count(const picture p,int most,unsigned *border,unsigned *outline){
    unsigned bleed=0;*border=*outline=0;
    for(int i=0;i<N*N;i++){
        const uint8_t *c=p+3*i;
        if(c[2]>most){++bleed;continue;}
        if(c[0]>8&&c[1]>8)++*border;
        else if((c[0]>8&&c[0]<247)||(c[1]>8&&c[1]<247))++*outline;
    }
    return bleed;
}
static unsigned changed(const picture a,const picture b){
    unsigned n=0;for(int i=0;i<N*N;i++)n+=memcmp(a+3*i,b+3*i,3)!=0;return n;
}
static void select_msaa(gp_render_options *o,int samples,int texels){
    setenv("GP_MSAA_TEXELS",texels?"1":"0",1);
    o->msaa=0;assert(gp_render_update(o));o->msaa=samples;assert(gp_render_update(o)); /* the switch is read when the programs are made */
}
int main(void){
    gp_render_options options={0,0,GP_RENDER_CRISP,1,1,0};
    assert(gp_render_configure(&options));
    if(SDL_Init(SDL_INIT_VIDEO))return 77;
    assert(gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("MSAA texels",0,0,N,N,SDL_WINDOW_HIDDEN|SDL_WINDOW_OPENGL);
    if(!window){SDL_Quit();return 77;}
    assert(gp_render_open(window));
    uint8_t art[16*8*4],holes[16*8*4];
    for(int y=0;y<8;y++)for(int x=0;x<16;x++){
        uint8_t *a=art+4*(16*y+x),*h=holes+4*(16*y+x);const int odd=(x+y)&1;
        const uint8_t red[]={255,0,0,255},green[]={0,255,0,255},blue[]={0,0,255,255},hole[]={0,0,255,0};
        memcpy(a,x>7?blue:odd?red:green,4);memcpy(h,x>7?blue:odd?hole:green,4);
    }
    const uint32_t opaque=gp_render_texture_rgba(16,8,art,sizeof art,GP_SAMPLE_WORLD),cut=gp_render_texture_rgba(16,8,holes,sizeof holes,GP_SAMPLE_WORLD),
        letters=gp_render_texture_rgba(16,8,art,sizeof art,GP_SAMPLE_NEAREST);
    assert(opaque&&cut&&letters);
    static picture off,plain,smooth,other;unsigned b,o,pb,po,bled;
    draw(off,opaque,0,GP_BLEND_OFF,.4f);assert(!count(off,1,&b,&o)&&!b&&!o);
    int ran=0;
    for(int samples=2;samples<=4;samples+=2){
        if(!gp_render_msaa_supported(samples)){printf("%dx MSAA: this driver has no exact %d samples\n",samples,samples);continue;}
        ran++;const int edge=samples==2?130:58;
        /* Texel borders: polygon edges alone, then both. */
        select_msaa(&options,samples,0);draw(plain,opaque,0,GP_BLEND_OFF,.4f);bled=count(plain,edge,&pb,&po);
        select_msaa(&options,samples,1);draw(smooth,opaque,0,GP_BLEND_OFF,.4f);assert(!count(smooth,edge,&b,&o));
        const unsigned moved=changed(plain,smooth);
        printf("%dx MSAA: %u of %d pixels mix two texels, %u before; %u outline, %u before; %u changed; %u showed the neighbouring art before\n",samples,b,N*N,pb,o,po,moved,bled);
        assert(b>300&&pb<b/8&&o>100&&moved<N*N/4);
        /* A cutout's holes, solid and added. The hidden colour of a hole is blue. */
        select_msaa(&options,samples,0);draw(plain,cut,1,GP_BLEND_OFF,.4f);count(plain,edge,&pb,&po);
        select_msaa(&options,samples,1);draw(smooth,cut,1,GP_BLEND_OFF,.4f);assert(!count(smooth,edge,&b,&o));
        printf("  cutout: %u outline pixels, %u before\n",o,po);
        assert(!b&&!pb);
        if(o<=po*2)printf("  this driver has no gl_SampleMask: cutouts keep their hard outline\n");
        draw(other,cut,1,GP_BLEND_ONE_ONE,.4f);assert(changed(smooth,other)==0);
        /* Every filter has a program of its own, made when it is chosen. Mesa's
         * software renderer blends magnified texels itself with anisotropy. */
        draw(smooth,opaque,0,GP_BLEND_OFF,.4f);count(smooth,edge,&b,&o);
        static const gp_render_filter filters[]={GP_RENDER_NEAREST,GP_RENDER_SHARP_BILINEAR,GP_RENDER_CRISP};
        static const char *const names[]={"nearest","sharp bilinear","anisotropic"};
        for(int i=0;i<3;i++){
            options.filter=filters[i];options.anisotropy=i==2&&gp_render_max_anisotropy()>=4?4:1;
            select_msaa(&options,samples,0);draw(plain,opaque,0,GP_BLEND_OFF,.4f);count(plain,edge,&pb,&po);
            if(pb>b/8){printf("  %s: this driver blends close texels itself\n",names[i]);select_msaa(&options,samples,1);continue;}
            select_msaa(&options,samples,1);draw(smooth,opaque,0,GP_BLEND_OFF,.4f);const unsigned beside=count(smooth,edge,&b,&o);unsigned cb,co;
            draw(smooth,cut,1,GP_BLEND_OFF,.4f);count(smooth,edge,&cb,&co);
            printf("  %s: %u pixels mix two texels, %u outline; cutout: %u outline\n",names[i],b,o,co);
            assert(!beside&&b>300&&!cb&&co>=o/2);
        }
        /* The filter alone changes, with MSAA on: the programs are made again. */
        options.filter=GP_RENDER_NEAREST;options.anisotropy=1;assert(gp_render_update(&options));draw(plain,opaque,0,GP_BLEND_OFF,.4f);
        options.filter=GP_RENDER_CRISP;assert(gp_render_update(&options));draw(smooth,opaque,0,GP_BLEND_OFF,.4f);assert(!changed(plain,smooth));
        /* Bilinear (Original) blends its texels itself. */
        options.filter=GP_RENDER_BILINEAR;options.anisotropy=1;assert(gp_render_update(&options));draw(smooth,opaque,0,GP_BLEND_OFF,.4f);
        select_msaa(&options,samples,0);draw(plain,opaque,0,GP_BLEND_OFF,.4f);assert(!changed(plain,smooth));
        options.filter=GP_RENDER_CRISP;
        /* Letters and HUD art keep their sampling. */
        select_msaa(&options,samples,0);draw(plain,letters,0,GP_BLEND_OFF,.4f);
        select_msaa(&options,samples,1);draw(smooth,letters,0,GP_BLEND_OFF,.4f);assert(!changed(plain,smooth));
        /* A frame that another begins over, as the engine's clear-screen call makes: never seen, and nothing of it stays. */
        draw(plain,opaque,0,GP_BLEND_OFF,.4f);
        assert(gp_render_begin(GP_RENDER_GAME,N,N,black));quad(opaque,0,GP_BLEND_OFF,1.1f);assert(gp_render_end());
        draw(smooth,opaque,0,GP_BLEND_OFF,.4f);assert(!changed(plain,smooth));
        /* Shown twice, or read after it was shown. */
        assert(gp_render_begin(GP_RENDER_GAME,N,N,black));quad(opaque,0,GP_BLEND_OFF,.4f);assert(gp_render_end());
        gp_render_present();gp_render_present();assert(gp_render_read_rgb(smooth,sizeof smooth));assert(!changed(plain,smooth));
    }
    /* Back to no anti-aliasing and to SMAA. */
    options.msaa=0;assert(gp_render_update(&options));draw(other,opaque,0,GP_BLEND_OFF,.4f);assert(!changed(off,other));
    options.smaa=1;assert(gp_render_update(&options));draw(plain,opaque,0,GP_BLEND_OFF,.4f);
    assert(gp_render_begin(GP_RENDER_GAME,N,N,black));quad(opaque,0,GP_BLEND_OFF,1.1f);assert(gp_render_end());
    draw(smooth,opaque,0,GP_BLEND_OFF,.4f);assert(!changed(plain,smooth)&&changed(off,smooth));
    gp_render_info info;assert(gp_render_get_info(&info));printf("%s\n",info.renderer);
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return ran?0:77;
}
