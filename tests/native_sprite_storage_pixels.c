#include "engine_geometry.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {WIDTH=160,HEIGHT=120};
static uint8_t pixels[32*16*4],expected[WIDTH*HEIGHT*3];
static unsigned draws;

static void sprite(uint32_t texture,int x,int y,unsigned flags,int alpha_enabled,
                   const gp_engine_rect *viewport) {
    gp_engine_sprite source={.source_width=15,.source_height=31,.x=x,.y=y};
    gp_engine_face face;char error[160];
    assert(gp_engine_decode_flagged_texture_sprite(&source,viewport,32,16,7,flags,alpha_enabled,&face,error,sizeof error));
    if(face.vertex_count) {
        assert(gp_render_draw(GP_RENDER_UI,texture,face.vertices,face.vertex_count,face.indices,face.index_count));++draws;
    }
    /* Independent physical-pixel mapping. The source is transposed on disk:
     * default logical (column,row) maps to physical (row,column). Caller turn
     * modes retain the original axes/scaling, including non-square sources.
     * This table uses no decoder vertices, UVs, flag-composition or indices. */
    int left=x<0?0:x,top=y<0?0:y,right=x+15,bottom=y+31;
    if(right>viewport->width)right=viewport->width;
    if(bottom>viewport->height)bottom=viewport->height;
    int sx=left-x,sy=top-y,w=right-left,h=bottom-top;
    for(int yy=top;yy<bottom;yy++)for(int xx=left;xx<right;xx++) {
        float a=(xx-left+0.5f)/w,b=(yy-top+0.5f)/h,px,py;
        switch(flags&~1u) {
            case 0:px=sy+h*b;py=sx+w*a;break;
            case 2:px=sy+h*(1-b);py=sx+w*a;break;
            case 4:px=sy+h*b;py=sx+w*(1-a);break;
            case 8:px=2*(sx+w*(1-a));py=0.5f*(sy+h*b);break;
            case 16:px=sy+h*(1-b);py=sx+w*(1-a);break;
            case 256:px=2*(sx+w*a);py=0.5f*(sy+h*(1-b));break;
            default:abort();
        }
        int tx=(int)floorf(px),ty=(int)floorf(py);
        assert(tx>=0 && tx<32 && ty>=0 && ty<16);
        int dx=xx+viewport->x,dy=yy+viewport->y;assert(dx>=0 && dx<WIDTH && dy>=0 && dy<HEIGHT);
        const uint8_t *in=pixels+((size_t)ty*32+tx)*4;
        uint8_t *out=expected+((size_t)dy*WIDTH+dx)*3;
        unsigned alpha=(flags&1u)&&alpha_enabled?128:255;
        for(unsigned c=0;c<3;c++)out[c]=(uint8_t)((in[c]*alpha+out[c]*(255-alpha)+127)/255);
    }
}

int main(int argc,char **argv) {
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options) && gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native sprite storage fixture",0,0,WIDTH,HEIGHT,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window && gp_render_open(window));const float black[]={0,0,0};
    if(!gp_render_begin(GP_RENDER_GAME,WIDTH,HEIGHT,black)) {
        assert(samples && strstr(gp_render_error(),"samples"));
        printf("unsupported exact sample count %u: %s\n",samples,gp_render_error());
        gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 77;
    }
    /* The two rotated 2:1 mappings put sample centres exactly on odd
     * horizontal texel boundaries. Pair those neighbours so either valid
     * nearest-filter tie produces the same colour on every GL driver.
     * The independent coordinate oracle above still checks every pixel. */
    for(unsigned y=0;y<16;y++)for(unsigned x=0;x<32;x++) {
        unsigned pair_x=x&~1u;
        uint8_t *p=pixels+(y*32+x)*4;p[0]=(uint8_t)(8*pair_x);p[1]=(uint8_t)(16*y);
        p[2]=(uint8_t)(40+((pair_x^y)&7)*24);p[3]=255;
    }
    uint32_t texture=gp_render_texture_rgba(32,16,pixels,sizeof pixels,1);assert(texture);
    gp_engine_rect viewport={0,0,WIDTH,HEIGHT};
    const unsigned flags[]={0,1,2,4,8,16,256};
    for(unsigned i=0;i<sizeof flags/sizeof *flags;i++)sprite(texture,4+(int)i*22,4,flags[i],1,&viewport);
    sprite(texture,-4,44,0,1,&viewport);sprite(texture,30,-8,0,1,&viewport);
    sprite(texture,64,44,1,0,&viewport);sprite(texture,WIDTH-8,HEIGHT-10,1,1,&viewport);
    sprite(texture,855,85,1,1,&viewport);
    viewport=(gp_engine_rect){20,75,40,30};sprite(texture,-4,-8,0,1,&viewport);
    assert(gp_render_end());uint8_t actual[WIDTH*HEIGHT*3];assert(gp_render_read_rgb(actual,sizeof actual));
    unsigned lit=0;
    for(size_t i=0;i<sizeof actual;i++) {
        if(abs((int)actual[i]-expected[i])>1) {
            fprintf(stderr,"Sprite storage mismatch x%zu y%zu channel%zu: expected%u actual%u samples%u\n",
                i/3%WIDTH,i/3/WIDTH,i%3,expected[i],actual[i],samples);abort();
        }
        lit+=actual[i]!=0;
    }
    gp_render_info info;assert(gp_render_get_info(&info));assert(info.samples==samples && info.submitted_packets==draws && info.draw_calls<=draws && draws==12);
    gp_render_present();assert(gp_render_get_info(&info));assert(info.presented_frames==1 && info.last_present_phase==GP_RENDER_GAME);
    printf("Native sprite storage pixels: physical 32x16/logical 16x32, six orientations, alpha, clip/origin and empty actual boot call; samples=%u lit_channels=%u renderer=%s\n",samples,lit,info.renderer);
    assert(gp_render_texture_release(texture));gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
