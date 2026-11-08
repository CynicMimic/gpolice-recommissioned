#include "engine_quad_family.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum{WIDTH=160,HEIGHT=120,TW=32,TH=16};
static uint8_t images[2][TW*TH*4],expected[WIDTH*HEIGHT*3];
static unsigned draws;
static void paint_scaled(uint32_t texture,uint32_t entry,int x,unsigned packed,int outside){
    gp_engine_scaled_quad s={.source_x=1,.source_y=2,.source_width=20,.source_height=12,
        .x=x,.y=outside?100:76,.width=20,.height=12,.orientation=0,.top_rgb=packed,.bottom_rgb=packed};
    if(outside){s.source_x=-4;s.source_y=-4;s.source_width=s.width=40;s.source_height=s.height=20;}
    gp_engine_rect view={0,0,WIDTH,HEIGHT};gp_engine_quad_result out;char error[160];
    assert(gp_engine_decode_scaled_quad(entry,&s,&view,TW,TH,0,1,0,&out,error,sizeof error));
    assert(gp_render_draw(GP_RENDER_UI,texture,out.face.vertices,out.face.vertex_count,out.face.indices,out.face.index_count));
    ++draws;
    uint32_t tint=entry==0x49da44u?(packed<<16)|(packed<<8)|packed:0xffffffu;
    for(int sy=0;sy<s.height;++sy)for(int sx=0;sx<s.width;++sx){
        int tx=s.source_x+sx,ty=s.source_y+sy;
        if(tx<0)tx=0;if(tx>=TW)tx=TW-1;
        if(ty<0)ty=0;if(ty>=TH)ty=TH-1;
        const uint8_t *in=images[0]+((size_t)ty*TW+tx)*4;
        uint8_t *dst=expected+((size_t)(s.y+sy)*WIDTH+x+sx)*3;
        for(unsigned c=0;c<3;++c){unsigned t=(tint>>(16-8*c))&255;dst[c]=(uint8_t)((in[c]*t+127)/255);}
    }
}
static void paint(const uint32_t textures[2],gp_engine_direct_quad s,const gp_engine_rect *view,unsigned flags,int opacity,int keyed){
    gp_engine_quad_result out;char error[160];
    assert(gp_engine_decode_direct_quad(&s,view,TW,TH,flags,opacity,keyed,&out,error,sizeof error));
    if(!out.blend_enabled)for(unsigned i=0;i<4;++i)out.face.vertices[i].rgba[3]=255;
    assert(gp_render_draw(GP_RENDER_UI,textures[flags&1],out.face.vertices,out.face.vertex_count,out.face.indices,out.face.index_count));
    ++draws;
    /* Independent pixel copy: the original sends unclipped geometry and the
     * target clips it at the framebuffer, retaining the same physical UVs. */
    unsigned alpha=out.blend_enabled?s.alpha:255;
    for(int sy=0;sy<s.height;++sy)for(int sx=0;sx<s.width;++sx){
        int dx=s.x+view->x+sx,dy=s.y+view->y+sy;
        if(dx<0||dy<0||dx>=WIDTH||dy>=HEIGHT)continue;
        const uint8_t *in=images[flags&1]+((size_t)(s.source_y+sy)*TW+s.source_x+sx)*4;
        uint8_t *dst=expected+((size_t)dy*WIDTH+dx)*3;
        double a=(alpha/255.0)*(in[3]/255.0);
        for(unsigned c=0;c<3;++c)dst[c]=(uint8_t)(in[c]*a+dst[c]*(1-a)+.5);
    }
}
int main(int argc,char **argv){
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native direct quad fixture",0,0,WIDTH,HEIGHT,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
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
    for(unsigned i=0;i<8;++i){
        gp_engine_direct_quad s={1,2,20,12,4+(int)(i%4)*38,4+(int)(i/4)*35,(uint8_t)(i%4==0?0:i%4==1?128:255)};
        paint(textures,s,&view,i%8,(i/2)%2,i%2);
    }
    gp_engine_direct_quad edge={1,2,20,12,-4,90,128};
    paint(textures,edge,&view,1,0,1);
    edge.x=145;edge.y=90;paint(textures,edge,&view,0,1,0);
    paint_scaled(textures[0],0x49d0b4u,52,0,0);
    paint_scaled(textures[0],0x49da44u,82,0x80,0);
    paint_scaled(textures[0],0x49d0b4u,25,0,1);
    paint_scaled(textures[0],0x49da44u,80,0x80,1);
    assert(gp_render_end());uint8_t actual[sizeof expected];assert(gp_render_read_rgb(actual,sizeof actual));
    unsigned lit=0;for(size_t i=0;i<sizeof actual;++i){
        if(abs((int)actual[i]-expected[i])>2){fprintf(stderr,"Direct quad pixel mismatch %zu,%zu c%zu expected%u actual%u samples%u\n",i/3%WIDTH,i/3/WIDTH,i%3,expected[i],actual[i],samples);abort();}
        lit+=actual[i]!=0;
    }
    gp_render_info info;assert(gp_render_get_info(&info));assert(info.samples==samples&&info.submitted_packets==draws&&info.draw_calls<=draws&&draws==14);
    printf("Native direct/scaled quad pixels: crop, alpha/key, scaled tint and framebuffer clipping; samples%u lit%u renderer%s\n",samples,lit,info.renderer);
    for(unsigned i=0;i<2;++i)assert(gp_render_texture_release(textures[i]));
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();
}
