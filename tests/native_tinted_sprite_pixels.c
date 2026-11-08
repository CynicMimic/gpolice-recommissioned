#include "engine_tinted_sprite.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum{WIDTH=160,HEIGHT=120,TW=32,TH=16};
static uint8_t images[2][TW*TH*4],expected[WIDTH*HEIGHT*3];static unsigned draws;
static void paint(const uint32_t textures[2],gp_engine_sprite s,const gp_engine_rect *view,unsigned flags,int opacity,int keyed){
    gp_engine_tinted_sprite out;char error[160];
    assert(gp_engine_decode_tinted_sprite(&s,view,TW,TH,flags,opacity,keyed,&out,error,sizeof error));
    if(out.face.vertex_count){
        if(!out.blend_enabled)for(unsigned i=0;i<4;++i)out.face.vertices[i].rgba[3]=255;
        assert(gp_render_draw(GP_RENDER_UI,textures[flags&1],out.face.vertices,out.face.vertex_count,out.face.indices,out.face.index_count));++draws;
    }
    /*Independent integer source-pixel copy with RGB modulation and original
     * material alpha. Storage bit1 never transposes this primitive. */
    int left=s.x<0?0:s.x,top=s.y<0?0:s.y,right=s.x+s.source_width,bottom=s.y+s.source_height;
    if(right>view->width)right=view->width;
    if(bottom>view->height)bottom=view->height;
    unsigned alpha=(opacity||((flags&1)&&keyed))?s.rgba[3]:255;
    for(int y=top;y<bottom;++y)for(int x=left;x<right;++x){
        int sx=s.source_x+x-s.x,sy=s.source_y+y-s.y;assert(sx>=0&&sx<TW&&sy>=0&&sy<TH);
        const uint8_t *in=images[flags&1]+((size_t)sy*TW+sx)*4;
        int dx=x+view->x,dy=y+view->y;assert(dx>=0&&dx<WIDTH&&dy>=0&&dy<HEIGHT);
        uint8_t *dst=expected+((size_t)dy*WIDTH+dx)*3;double a=alpha/255.0*(in[3]/255.0);
        for(unsigned c=0;c<3;++c)dst[c]=(uint8_t)(in[c]*(s.rgba[c]/255.0)*a+dst[c]*(1-a)+.5);
    }
}
int main(int argc,char **argv){
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native tinted sprite fixture",0,0,WIDTH,HEIGHT,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));const float black[]={0,0,0};
    if(!gp_render_begin(GP_RENDER_GAME,WIDTH,HEIGHT,black)){
        assert(samples&&strstr(gp_render_error(),"samples"));printf("unsupported exact sample count %u: %s\n",samples,gp_render_error());
        gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 77;
    }
    for(unsigned keyed=0;keyed<2;++keyed)for(unsigned y=0;y<TH;++y)for(unsigned x=0;x<TW;++x){
        uint8_t *p=images[keyed]+(y*TW+x)*4;p[0]=(uint8_t)(x*8);p[1]=(uint8_t)(y*16);p[2]=(uint8_t)(40+((x^y)&7)*24);
        p[3]=keyed&&((x+y)%5==0)?0:255;
    }
    uint32_t textures[2];for(unsigned i=0;i<2;++i){textures[i]=gp_render_texture_rgba(TW,TH,images[i],sizeof images[i],1);assert(textures[i]);}
    gp_engine_rect view={0,0,WIDTH,HEIGHT};
    for(unsigned i=0;i<16;++i){
        gp_engine_sprite s={.source_x=1,.source_y=2,.source_width=20,.source_height=12,.x=4+(int)(i%4)*36,.y=4+(int)(i/4)*24,.rgba={160,220,80,128}};
        if(i==12)s.rgba[3]=0;
        if(i==13)s.rgba[3]=255;
        paint(textures,s,&view,i%8,(i/2)%2,i%2);
    }
    gp_engine_sprite s={.source_width=20,.source_height=12,.x=-4,.y=90,.rgba={220,160,255,128}};
    paint(textures,s,&view,1,0,1);s.x=30;s.y=-4;paint(textures,s,&view,2,1,0);
    s.x=155;s.y=112;paint(textures,s,&view,7,0,0);s.x=999;paint(textures,s,&view,7,0,0);
    view=(gp_engine_rect){55,95,16,12};s.x=-3;s.y=-2;paint(textures,s,&view,6,1,0);
    assert(gp_render_end());uint8_t actual[sizeof expected];assert(gp_render_read_rgb(actual,sizeof actual));
    unsigned lit=0;for(size_t i=0;i<sizeof actual;++i){
        if(abs((int)actual[i]-expected[i])>2){fprintf(stderr,"Tinted pixel mismatch %zu,%zu c%zu expected%u actual%u samples%u\n",i/3%WIDTH,i/3/WIDTH,i%3,expected[i],actual[i],samples);abort();}
        lit+=actual[i]!=0;
    }
    gp_render_info info;assert(gp_render_get_info(&info));assert(info.samples==samples&&info.submitted_packets==draws&&info.draw_calls<=draws&&draws==20);
    printf("Native tinted pixels: physical non-square texture, RGBA/keyed/general-alpha combinations, clipped source and viewport origin; samples%u lit%u renderer%s\n",samples,lit,info.renderer);
    for(unsigned i=0;i<2;++i)assert(gp_render_texture_release(textures[i]));
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();
}
