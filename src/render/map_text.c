/* C037 original atlas and case, with independent destination-only scale. */
#include "map_text.h"
#include "presentation_memory.h"
static int enabled;
void gp_map_text_configure(int scale_map){enabled=!!scale_map;}
static unsigned factor(const gp_engine_view *v) {
    unsigned w=gp_presentation_word(v,0x531938),h=gp_presentation_word(v,0x53193c);
    if(w<960||w>8192||h<720||h>8192)return 1;
    unsigned n=(h+360)/720;return n>4?4:n;
}
static int context(gp_engine_view *v) {
    gp_render_phase phase;return enabled&&gp_native_engine_view(v)&&gp_native_engine_phase(&phase)&&phase==GP_RENDER_GAME;
}
static void glyph(const gp_engine_view *view,unsigned ch,uint8_t out[4]) {
    if(!view->read(view->context,0x50a308+(ch-32)*4,out,4))gp_presentation_fail("Unmapped original map font atlas");
}
int gp_map_text_width(uint32_t string,uint32_t *out) {
    gp_engine_view v;if(!out||!context(&v))return 0;
    unsigned mult=factor(&v),shift=gp_presentation_half(&v,0x531fa0);if(mult==1||shift>1)return 0;
    char text[4096];int length=gp_presentation_string(&v,string,text,sizeof text);if(length<0)return 0;
    unsigned width=0;for(int i=0;i<length;++i) {
        unsigned ch=(unsigned char)text[i],advance=6;
        if(ch>=33&&ch<=122){uint8_t g[4];glyph(&v,ch,g);advance=g[3];}
        width+=(advance<<shift)*mult;
    }
    *out=width;return 1;
}
int gp_map_text_entry(uint32_t string,uint32_t x_arg,uint32_t y_arg,uint32_t red,uint32_t stack,int clipped) {
    gp_engine_view v;if(!context(&v))return 0;
    unsigned mult=factor(&v),shift=gp_presentation_half(&v,0x531fa0);if(mult==1||shift>1||stack>UINT32_MAX-16)return 0;
    char text[4096];int length=gp_presentation_string(&v,string,text,sizeof text);if(length<0)return 0;
    int64_t x=(int32_t)x_arg;int y=(int32_t)y_arg,left=0,top=0;
    int right=(int32_t)gp_presentation_word(&v,0x531938),bottom=(int32_t)gp_presentation_word(&v,0x53193c);
    unsigned height=(7u<<shift)*mult;
    if(clipped) {
        left=(int16_t)gp_presentation_half(&v,0x531fb6);top=(int16_t)gp_presentation_half(&v,0x531fb4);
        right=(int16_t)gp_presentation_half(&v,0x531f9e);bottom=(int16_t)gp_presentation_half(&v,0x531f9c);
    } else {
        uint32_t caller=gp_presentation_word(&v,stack);
        if(caller>=0x45e500&&caller<=0x45e624&&y>=0&&y<20)y=bottom/20;
        if((int64_t)y+height>bottom)y=bottom-(int)height-2;
    }
    uint8_t rgba[4]={(uint8_t)red,(uint8_t)gp_presentation_word(&v,stack+4),
        (uint8_t)gp_presentation_word(&v,stack+8),(gp_presentation_word(&v,stack+12)&1)?128:255};
    uint32_t atlas=gp_presentation_word(&v,0x531f90);
    for(int i=0;i<length;++i) {
        unsigned ch=(unsigned char)text[i],advance=6u<<shift;
        if(ch>=33&&ch<=122) {
            uint8_t g[4];glyph(&v,ch,g);unsigned sw=(unsigned)g[2]<<shift,dw=sw*mult;
            if(x>=left&&y>=top&&(int64_t)x+dw<=right&&(int64_t)y+height<=bottom) {
                gp_engine_sprite sprite={(unsigned)g[0]<<shift,(unsigned)g[1]<<shift,sw,7u<<shift,(int)x,y,dw,height,{0}};
                for(unsigned c=0;c<4;++c)sprite.rgba[c]=rgba[c];
                if(!gp_native_engine_sprite_draw(atlas,&sprite))gp_presentation_fail("Native map sprite rejected");
            }
            advance=(unsigned)g[3]<<shift;
        }
        x+=advance*mult;
    }
    return 1;
}
uint32_t gp_map_scale_word(uint32_t original,int layout) {
    gp_engine_view v;if(!context(&v))return original;
    unsigned mult=factor(&v);if(mult==1)return original;
    unsigned exponent=layout?(mult>2?3:2):2;
    return exponent<<16;
}
