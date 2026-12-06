#include "native_render.h"
#include "engine_geometry.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "hud_geometry.h"
static unsigned green(const uint8_t *p,int x,int y){return p[(y*128+x)*3+1];}
static void box(int x,int y,int w,int h,unsigned channel,uint32_t texture){
    gp_render_vertex v[4]={{x,y,1,1,0,0,{0}},{x+w,y,1,1,1,0,{0}},
        {x+w,y+h,1,1,1,1,{0}},{x,y+h,1,1,0,1,{0}}};
    for(unsigned i=0;i<4;i++){v[i].rgba[channel]=255;v[i].rgba[3]=255;}
    const uint32_t ix[]={0,1,2,0,2,3};assert(gp_render_draw(GP_RENDER_UI,texture,v,4,ix,6));
}
static void bounds(const uint8_t *p,unsigned channel,int *x0,int *y0,int *x1,int *y1){
    *x0=128;*y0=96;*x1=*y1=-1;
    for(int y=0;y<96;y++)for(int x=0;x<128;x++)if(p[(y*128+x)*3+channel]>127){
        if(x<*x0)*x0=x;if(x>*x1)*x1=x;if(y<*y0)*y0=y;if(y>*y1)*y1=y;
    }
}
/* Real packed artwork, rather than opaque synthetic glyph rectangles. */
static uint32_t read32(FILE *f){uint8_t b[4];assert(fread(b,1,4,f)==4);return b[0]|b[1]<<8|b[2]<<16|(uint32_t)b[3]<<24;}
static uint32_t real_atlas(unsigned source_width,gp_hud_glyph glyphs[64],unsigned *count){
    const char *path=getenv("GP_HUD_TEST_PACK");assert(path);FILE *f=fopen(path,"rb");assert(f);
    char magic[8];assert(fread(magic,1,8,f)==8&&!memcmp(magic,"GPHUD004",8));unsigned n=read32(f);
    for(unsigned e=0;e<n;e++){
        (void)read32(f);(void)read32(f);uint32_t h[10];for(unsigned i=0;i<10;i++)h[i]=read32(f);
        gp_hud_glyph cells[64];assert(h[9]<=64);
        for(unsigned i=0;i<h[9];i++){
            uint32_t v[12];for(unsigned k=0;k<12;k++)v[k]=read32(f);
            cells[i]=(gp_hud_glyph){v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],{0}};
            for(unsigned k=0;k<4;k++)memcpy(&cells[i].ink[k],&v[k+8],4);
        }
        if(h[7]&&h[1]==source_width){
            uint8_t *rgba=malloc(h[8]);assert(rgba&&fread(rgba,1,h[8],f)==h[8]);
            uint32_t t=gp_render_texture_rgba(h[4],h[5],rgba,h[8],1);free(rgba);assert(t);
            assert(gp_render_texture_hud(t,h[1],h[2],h[6],1)&&gp_render_texture_hud_glyphs(t,cells,h[9]));
            memcpy(glyphs,cells,h[9]*sizeof *cells);*count=h[9];fclose(f);return t;
        }
        assert(!fseek(f,(long)h[8]*2,SEEK_CUR));
    }
    assert(0);return 0;
}
static void glyph_draw(uint32_t atlas,unsigned source_width,const gp_hud_glyph *g,float x,float y,float scale,unsigned colour){
    float w=g->sw*scale,h=g->sh*scale,u=(float)g->sx/source_width,v=(float)g->sy/source_width;
    float u1=(float)(g->sx+g->sw)/source_width,v1=(float)(g->sy+g->sh)/source_width;
    gp_render_vertex q[4]={{x,y,1,1,u,v,{0}},{x+w,y,1,1,u1,v,{0}},{x+w,y+h,1,1,u1,v1,{0}},{x,y+h,1,1,u,v1,{0}}};
    for(unsigned i=0;i<4;i++){q[i].rgba[colour]=255;q[i].rgba[3]=255;}
    const uint32_t idx[]={0,1,2,0,2,3};assert(gp_render_draw(GP_RENDER_UI,atlas,q,4,idx,6));
}
/* Target percentages use just the upper-left 12x14 (6x7 on the small font)
 * of the percent tile. Compare the cropped sprite with the same pixels of
 * the complete tile at the same screen scale. */
static void target_percent_check(uint32_t atlas,unsigned sw){
    const float black[3]={0};
    const gp_engine_rect viewport={0,0,1919,1079};
    gp_engine_sprite sprite={.source_x=sw/4,.source_y=sw*11/16,
        .source_width=sw/8,.source_height=sw*7/32,.x=234,.y=91,
        .width=64,.height=126,.rgba={255,0,0,128}};
    uint8_t reference[128*96*3],pixels[sizeof reference];
    for(unsigned cropped=0;cropped<=1;cropped++){
        if(cropped){
            sprite.source_width=sw*3/32;sprite.source_height=sw*7/64;
            sprite.width=48;sprite.height=63;
        }
        gp_engine_face face;char error[128];
        assert(gp_engine_decode_sprite(&sprite,&viewport,sw,sw,&face,error,sizeof error));
        /* Translate the captured destination into the fixture's framebuffer. */
        for(unsigned i=0;i<face.vertex_count;i++){
            face.vertices[i].x+=36-234;face.vertices[i].y+=16-91;
        }
        assert(gp_render_begin(GP_RENDER_GAME,128,96,black));
        assert(gp_render_draw(GP_RENDER_UI,atlas,face.vertices,face.vertex_count,face.indices,face.index_count));
        assert(gp_render_end()&&gp_render_read_rgb(pixels,sizeof pixels));
        if(!cropped)memcpy(reference,pixels,sizeof reference);
    }
    unsigned lit=0;
    for(int y=0;y<96;y++)for(int x=0;x<128;x++){
        size_t at=(y*128+x)*3;
        int expected=x<36+48 && y<16+63 ? reference[at] : 0;
        assert(abs((int)pixels[at]-expected)<=1);
        lit+=pixels[at]>32;
    }
    assert(lit>0);
    printf("Target percent, %u-wide atlas: %u lit pixels match the cropped reference\n",sw,lit);
}
static void real_font_checks(void){
    const float black[3]={0};uint8_t pixels[128*96*3];
    for(unsigned sw=128;sw>=64;sw/=2){
        gp_hud_glyph g[64];unsigned count;uint32_t atlas=real_atlas(sw,g,&count);assert(count==60);
        target_percent_check(atlas,sw);
        const char *numbers[]={"100","99","5","1","0","96"};float scale=96.f/sw;
        for(unsigned k=0;k<sizeof numbers/sizeof *numbers;k++){
            assert(gp_render_begin(GP_RENDER_GAME,128,96,black));
            gp_render_hud_layout_begin(GP_HUD_SHIELD);box(40,12,64,64,2,0);
            gp_render_hud_number_scope(1);
            for(unsigned j=0;numbers[k][j];j++)glyph_draw(atlas,sw,&g[49+numbers[k][j]-'0'],44+j*12,20,scale,1);
            gp_render_hud_number_scope(0);
            /* The real same-atlas warning stays beneath the ring. */
            for(unsigned j=0;j<8;j++)glyph_draw(atlas,sw,&g["CRITICAL"[j]-42],40+j*8,78,64.f/sw,0);
            gp_render_hud_layout_end();assert(gp_render_end());assert(gp_render_read_rgb(pixels,sizeof pixels));
            int x0,y0,x1,y1;bounds(pixels,1,&x0,&y0,&x1,&y1);
            float cx=(x0+x1+1)*.5f,cy=(y0+y1+1)*.5f;
            printf("actual atlas %u health %s core centre %.2f,%.2f expected 92.16,35.84\n",sw,numbers[k],cx,cy);
            assert(fabsf(cx-92.16f)<=1&&fabsf(cy-35.84f)<=1);
            bounds(pixels,0,&x0,&y0,&x1,&y1);assert(y0>=69&&y1<80&&x1<125);
        }
        /* Letters reported with disconnected lines: test the empty margin
         * below each actual glyph, after GPU UV remapping and linear sampling. */
        for(const char *c="EMNQU";*c;c++){
            assert(gp_render_begin(GP_RENDER_GAME,128,96,black));
            const gp_hud_glyph *cell=&g[*c-42];glyph_draw(atlas,sw,cell,30,20,256.f/sw,1);
            assert(gp_render_end());assert(gp_render_read_rgb(pixels,sizeof pixels));
            int y=(int)ceilf(20+(cell->ink[3]+2.25f)*256.f/sw);
            for(;y<90;y++)for(int x=8;x<80;x++)assert(green(pixels,x,y)<=1);
        }
        /* The post-demo transition draws the gameplay font in a frontend
         * frame. The cache must replay the remapped cell exactly once. */
        uint8_t gameplay[sizeof pixels];
        for(unsigned frame=0;frame<3;frame++){
            assert(gp_render_begin(frame?GP_RENDER_FRONTEND:GP_RENDER_GAME,128,96,black));
            glyph_draw(atlas,sw,&g[49],36,30,128.f/sw,1);
            assert(gp_render_end()&&gp_render_read_rgb(pixels,sizeof pixels));
            if(frame==0){
                int x0,y0,x1,y1;bounds(pixels,1,&x0,&y0,&x1,&y1);
                assert(x1>=x0&&y1>=y0);
                memcpy(gameplay,pixels,sizeof pixels);
            }else assert(memcmp(pixels,gameplay,sizeof pixels)==0);
        }
        assert(gp_render_texture_release(atlas));
    }
    puts("PASS: real Maz cells have clean margins; real 100/99/5/1/0/96 core centres and CRITICAL separation");
}
int main(void){
    if(getenv("GP_TEST_LEGACY"))gp_render_legacy_configure(1);
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Private HUD pixels",0,0,128,96,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window||!gp_render_open(window)){fprintf(stderr,"%s\n",gp_render_error());return 1;}
    gp_render_hud_configure(1);
    const float black[3]={0};assert(gp_render_begin(GP_RENDER_GAME,128,96,black));
    gp_render_vertex line[2]={{24,24.5f,1,1,0,0,{0,100,0,255}},{80,24.5f,1,1,0,0,{0,100,0,255}}};
    assert(gp_render_lines(GP_RENDER_UI,line,2));
    gp_render_hud_scope(1);line[0].y=line[1].y=56.5f;
    assert(gp_render_lines(GP_RENDER_UI,line,2));
    gp_render_hud_scope(0);line[0].y=line[1].y=80.5f;
    assert(gp_render_lines(GP_RENDER_UI,line,2));
    /* Original additive HUD ignores its raw vertex alpha. A glow must add
       light over the scene, never attenuate the background or halve the core. */
    gp_render_vertex q[4]={{90,52,1,1,0,0,{20,30,40,255}},{110,52,1,1,0,0,{20,30,40,255}},
        {110,72,1,1,0,0,{20,30,40,255}},{90,72,1,1,0,0,{20,30,40,255}}};
    const uint32_t idx[]={0,1,2,0,2,3};const uint8_t fog[3]={0};
    assert(gp_render_draw(GP_RENDER_UI,0,q,4,idx,6));
    for(unsigned i=0;i<4;i++){q[i].rgba[0]=q[i].rgba[2]=0;q[i].rgba[1]=100;q[i].rgba[3]=128;}
    gp_render_material add={.blend=GP_BLEND_ONE_ONE};gp_render_hud_scope(1);
    assert(gp_render_draw_material(&add,0,q,4,idx,6,1,fog));gp_render_hud_scope(0);
    assert(gp_render_end());uint8_t pixels[128*96*3];assert(gp_render_read_rgb(pixels,sizeof pixels));
    printf("line samples plain=%u,%u phosphor=%u,%u restored=%u,%u\n",green(pixels,48,24),green(pixels,48,23),green(pixels,48,56),green(pixels,48,55),green(pixels,48,80),green(pixels,48,79));
    assert(green(pixels,48,24)==100&&green(pixels,48,23)==0);
    assert(green(pixels,48,56)>=109&&green(pixels,48,56)<=111&&green(pixels,48,55)>0);
    assert(green(pixels,48,80)==100&&green(pixels,48,79)==0);
    const uint8_t *sample=pixels+(62*128+100)*3;
    printf("additive background/core sample=%u,%u,%u\n",sample[0],sample[1],sample[2]);
    assert(sample[0]==20&&sample[1]>=139&&sample[1]<=141&&sample[2]==40);
    /* OEM thick-line endpoint offsets form skewed/reversed quads, not the
       positive axis-aligned rectangles used by the weapon bar. Compare the
       complete image with the ordinary path so disappearance is detected. */
    uint8_t original[sizeof pixels];
    for(int enabled=0;enabled<2;enabled++){
        assert(gp_render_begin(GP_RENDER_GAME,128,96,black));
        gp_render_hud_scope(enabled);
        const float shape[3][8]={{64,30,64,66,63,65,63,31},
            {46,48,82,48,81,47,47,47},{90,80,70,70,69,69,89,79}};
        for(unsigned n=0;n<3;n++){
            for(unsigned i=0;i<4;i++)q[i]=(gp_render_vertex){shape[n][i*2],shape[n][i*2+1],1,1,0,0,{0,100,0,128}};
            assert(gp_render_draw_material(&add,0,q,4,idx,6,1,fog));
        }
        gp_render_hud_scope(0);assert(gp_render_end());
        assert(gp_render_read_rgb(pixels,sizeof pixels));
        if(!enabled)memcpy(original,pixels,sizeof pixels);
        else assert(!memcmp(original,pixels,sizeof pixels));
    }
    unsigned lit=0;for(unsigned i=1;i<sizeof pixels;i+=3)lit+=pixels[i]>0;
    assert(lit>40);printf("OEM crosshair quads: %u lit pixels; enabled/fallback images identical\n",lit);
    assert(gp_render_begin(GP_RENDER_GAME,128,96,black));
    gp_render_hud_layout_begin(GP_HUD_RADAR);box(20,10,80,20,2,0);gp_render_hud_layout_end();
    gp_render_hud_layout_begin(GP_HUD_HEADING);box(96,12,4,4,0,0);gp_render_hud_layout_end();
    box(4,70,5,5,1,0); /* Following ordinary geometry must stay put. */
    assert(gp_render_end());assert(gp_render_read_rgb(pixels,sizeof pixels));
    int x0,y0,x1,y1;bounds(pixels,2,&x0,&y0,&x1,&y1);
    assert(x0==28&&x1==91&&y0==12&&y1==27);
    bounds(pixels,0,&x0,&y0,&x1,&y1);assert(x1-x0+1==4&&y1-y0+1==4&&x0==88&&y0==13);
    bounds(pixels,1,&x0,&y0,&x1,&y1);assert(x0==4&&y0==70&&x1==8&&y1==74);
    assert(gp_render_begin(GP_RENDER_GAME,128,96,black));
    gp_render_hud_layout_begin(GP_HUD_RADAR);box(20,10,80,20,2,0);gp_render_hud_layout_end();
    gp_render_hud_layout_begin(GP_HUD_HEADING);
    box(96,12,4,4,0,0);box(96,12,4,4,0,0);box(20,12,4,4,1,0);box(20,12,4,4,1,0);
    gp_render_hud_layout_end();assert(gp_render_end());assert(gp_render_read_rgb(pixels,sizeof pixels));
    bounds(pixels,0,&x0,&y0,&x1,&y1);assert(x0==88&&x1==91&&y0==13&&y1==16);
    bounds(pixels,1,&x0,&y0,&x1,&y1);assert(x0==28&&x1==31&&y0==13&&y1==16);
    assert(gp_render_begin(GP_RENDER_GAME,128,96,black));
    gp_render_hud_layout_begin(GP_HUD_ALTITUDE);box(20,50,10,10,1,0);gp_render_hud_layout_end();
    gp_render_hud_layout_begin(GP_HUD_WEAPONS);box(70,50,20,10,2,0);gp_render_hud_layout_end();
    assert(gp_render_end());assert(gp_render_read_rgb(pixels,sizeof pixels));
    bounds(pixels,1,&x0,&y0,&x1,&y1);assert(x0==4&&y1==91);
    bounds(pixels,2,&x0,&y0,&x1,&y1);assert(x1==123&&y1==91);
    uint8_t white[128*128*4];memset(white,255,sizeof white);
    uint32_t atlas=gp_render_texture_rgba(128,128,white,sizeof white,1);assert(atlas&&gp_render_texture_hud(atlas,8,8,4,1));
    assert(gp_render_begin(GP_RENDER_GAME,128,96,black));
    gp_render_hud_layout_begin(GP_HUD_SHIELD);box(80,10,20,20,2,0);
    gp_render_hud_number_scope(1);box(81,11,8,8,1,atlas);gp_render_hud_number_scope(0);
    box(80,32,28,8,0,atlas); /* Wider critical warning shares the atlas, not the number scope. */
    gp_render_hud_layout_end();
    assert(gp_render_end());assert(gp_render_read_rgb(pixels,sizeof pixels));
    bounds(pixels,2,&x0,&y0,&x1,&y1);assert(x1==123&&y0==4);
    bounds(pixels,1,&x0,&y0,&x1,&y1);assert(x0==111&&x1==117&&y0==10&&y1==16);
    bounds(pixels,0,&x0,&y0,&x1,&y1);assert(x0==96&&x1==123&&y0==26&&y1==33);
    gp_render_hud_configure(0);assert(gp_render_begin(GP_RENDER_GAME,128,96,black));
    gp_render_hud_layout_begin(GP_HUD_RADAR);box(20,10,80,20,2,0);gp_render_hud_layout_end();
    assert(gp_render_end());assert(gp_render_read_rgb(pixels,sizeof pixels));
    bounds(pixels,2,&x0,&y0,&x1,&y1);assert(x0==20&&x1==99&&y0==10&&y1==29);
    puts("PASS: radar scale, fixed marker size, corner margins, centred smaller digits, following-draw and disabled-layout isolation");
    gp_render_hud_configure(1);real_font_checks();
    for(unsigned intensity=0;intensity<=100;intensity+=100){
        gp_render_hud_intensity(intensity);assert(gp_render_begin(GP_RENDER_GAME,128,96,black));
        gp_render_hud_scope(1);line[0].y=line[1].y=56.5f;assert(gp_render_lines(GP_RENDER_UI,line,2));gp_render_hud_scope(0);
        gp_render_vertex sample_quad[4]={{90,52,1,1,0,0,{0,100,0,255}},{110,52,1,1,1,0,{0,100,0,255}},
            {110,72,1,1,1,1,{0,100,0,255}},{90,72,1,1,0,1,{0,100,0,255}}};
        assert(gp_render_draw(GP_RENDER_UI,atlas,sample_quad,4,idx,6));
        for(unsigned j=0;j<4;j++)sample_quad[j].y+=22;
        assert(gp_render_draw(GP_RENDER_UI,0,sample_quad,4,idx,6));
        assert(gp_render_end());assert(gp_render_read_rgb(pixels,sizeof pixels));
        printf("intensity %u: analytic core %u halo %u\n",intensity,green(pixels,48,56),green(pixels,48,55));
        assert(green(pixels,100,62)==(intensity?150:100)&&green(pixels,100,84)==100);
        if(!intensity)assert(green(pixels,48,56)==100&&green(pixels,48,55)==0);
        else assert(green(pixels,48,56)>=179&&green(pixels,48,56)<=181&&green(pixels,48,55)>6);
    }
    gp_render_hud_intensity(50);
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();
    puts("PASS: phosphor core gain, smooth halo and following vanilla draw isolation");
}
