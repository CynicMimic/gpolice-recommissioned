/* Source-owned original bitmap HUD letters for native host strings such as FPS.
 * Atlas content and glyph origins come from original engine resources. */
#include "bitmap_text.h"
#include <limits.h>
#include <string.h>

static int read_word(const gp_engine_view *v,uint32_t address,uint32_t *out){
    uint8_t b[4];if(!v->read(v->context,address,b,4))return 0;
    *out=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;return 1;
}
int gp_bitmap_text_prepare(const gp_engine_view *v,const char *text,int x,int y,
                           unsigned scale,const uint8_t rgba[4],
                           gp_bitmap_glyph *out,size_t capacity,size_t *count){
    if(count)*count=0;
    if(!v||!v->read||!text||!rgba||!out||!count||!scale||scale>32)return 0;
    size_t length=0;while(length<256&&text[length])length++;
    if(length==256||(int64_t)x+(int64_t)length*6*scale>INT_MAX||(int64_t)y+6*scale>INT_MAX)return 0;
    size_t used=0;unsigned factor=scale==1?1:2,source_size=6*factor;
    for(size_t i=0;i<length;i++){
        unsigned ch=(unsigned char)text[i];if(ch>='a'&&ch<='z')ch-=32;
        if(ch<42||ch>90)continue;
        if(used>=capacity)return 0;
        uint32_t sx,sy,address=0x509ab0+(ch-42)*8;
        if(!read_word(v,address,&sx)||!read_word(v,address+4,&sy)||sx>(unsigned)INT_MAX/factor||sy>(unsigned)INT_MAX/factor)return 0;
        gp_bitmap_glyph *g=&out[used++];g->handle=scale==1?0x514d98:0x514df4;
        g->sprite=(gp_engine_sprite){(int)(sx*factor),(int)(sy*factor),(int)source_size,(int)source_size,
            x+(int)(i*6*scale),y,(int)(6*scale),(int)(6*scale),{0}};
        memcpy(g->sprite.rgba,rgba,4);
    }
    *count=used;return 1;
}
int gp_bitmap_text_draw(const char *text,int x,int y,unsigned scale,const uint8_t rgba[4]){
    gp_engine_view view;if(!gp_native_engine_view(&view))return 0;
    gp_bitmap_glyph glyphs[256];size_t count;
    if(!gp_bitmap_text_prepare(&view,text,x,y,scale,rgba,glyphs,256,&count))return 0;
    for(size_t i=0;i<count;i++)if(!gp_native_engine_sprite_draw(glyphs[i].handle,&glyphs[i].sprite))return 0;
    return 1;
}
