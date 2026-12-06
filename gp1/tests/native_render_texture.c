#include "engine_texture.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void){
    uint8_t tex[32]={4,0,1,0,0,0,5,0,255,255,255,0,4,0,0,0,2,0,0,0,3,0,0,0};
    uint8_t pal[]={1,0,4,128,0,0,0,63,0,0,0,63,0,0,0,63};
    uint8_t bmp4[]={1,0,4,0,1,0,4,0,9,0,2,0,0x10,0x32};
    uint8_t bmp8[]={1,0,4,0,1,0,4,0,9,0,0,0,0,1,2,3};
    gp_engine_blob palette={pal,sizeof pal,0,1},bitmap={bmp4,sizeof bmp4,0,1};
    gp_engine_texture_description d;gp_engine_image image={0};char error[256];
    assert(gp_engine_texture_describe(tex,sizeof tex,&d,error,sizeof error));
    assert(gp_engine_texture_decode(&d,&palette,&bitmap,&image,error,sizeof error));
    const uint8_t expected[]={0,0,0,0,252,0,0,255,0,252,0,255,0,0,252,255};
    assert(image.width==4 && image.height==1 && image.bytes==16 && !memcmp(image.rgba,expected,16));gp_engine_image_free(&image);
    tex[6]=1;assert(gp_engine_texture_describe(tex,sizeof tex,&d,error,sizeof error));bitmap.data=bmp8;bitmap.size=sizeof bmp8;
    assert(gp_engine_texture_decode(&d,&palette,&bitmap,&image,error,sizeof error));assert(!memcmp(image.rgba,expected,16));gp_engine_image_free(&image);
    tex[6]=0;assert(gp_engine_texture_describe(tex,sizeof tex,&d,error,sizeof error));
    assert(gp_engine_texture_decode(&d,&palette,&bitmap,&image,error,sizeof error));assert(image.rgba[3]==255);gp_engine_image_free(&image);
    /* Invalid inputs leave the output untouched, with a diagnostic. */
    gp_engine_image untouched={91,92,93,94,NULL};image=untouched;
    bmp8[15]=4;assert(!gp_engine_texture_decode(&d,&palette,&bitmap,&image,error,sizeof error)&&error[0]);assert(!memcmp(&image,&untouched,sizeof image));bmp8[15]=3;
    pal[7]=64;assert(!gp_engine_texture_decode(&d,&palette,&bitmap,&image,error,sizeof error));pal[7]=63;
    palette.size--;assert(!gp_engine_texture_decode(&d,&palette,&bitmap,&image,error,sizeof error));palette.size++;
    bitmap.size--;assert(!gp_engine_texture_decode(&d,&palette,&bitmap,&image,error,sizeof error));bitmap.size++;
    bmp8[2]=6;assert(!gp_engine_texture_decode(&d,&palette,&bitmap,&image,error,sizeof error));bmp8[2]=4;
    bmp8[10]=99;assert(!gp_engine_texture_decode(&d,&palette,&bitmap,&image,error,sizeof error));bmp8[10]=0;
    pal[2]=5;assert(!gp_engine_texture_decode(&d,&palette,&bitmap,&image,error,sizeof error));pal[2]=4;
    assert(!gp_engine_texture_describe(tex,31,&d,error,sizeof error));tex[0]=3;assert(!gp_engine_texture_describe(tex,32,&d,error,sizeof error));tex[0]=4;
    tex[12]=17;tex[6]=4;assert(!gp_engine_texture_describe(tex,32,&d,error,sizeof error));tex[12]=4;
    tex[16]=0;assert(!gp_engine_texture_describe(tex,32,&d,error,sizeof error));
    puts("PASS original indexed TEX/PAL/BMP: low/high nibble order,8-bit indices,RGB6,index0 key,opaque black,strict bounds and fail-before-output errors");
}
