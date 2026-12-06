#include "native_haze.h"
#include "engine_geometry.h"
#include "../src/world_options.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int legacy;
int gp_render_legacy_effects_available(void){return 0;}
int gp_render_is_legacy(void){return legacy;}
static GPWorldDiagnostics ranges;
GPWorldDiagnostics gp_world_options_diagnostics(void){return ranges;}
static unsigned char memory[0x600000];static gp_haze_frame frame;static int active,sets,finished;
static int read_source(void *c,uint32_t p,void *out,size_t n){(void)c;if(p>sizeof memory||n>sizeof memory-p)return 0;memcpy(out,memory+p,n);return 1;}
static void u32(uint32_t p,uint32_t v){memcpy(memory+p,&v,4);}
static void u16(uint32_t p,uint16_t v){memcpy(memory+p,&v,2);}
int gp_native_engine_active(void){return 1;}
int gp_native_engine_phase(gp_render_phase *p){*p=GP_RENDER_GAME;return 1;}
int gp_native_engine_view(gp_engine_view *v){*v=(gp_engine_view){.read=read_source,.near_depth=1,.far_depth=32768};return 1;}
int gp_render_haze_set(const gp_haze_frame *h){frame=*h;active=1;sets++;return 1;}
int gp_render_haze_active(void){return active;}
int gp_render_haze_world_pending(void){return active&&!finished;}
const char *gp_render_error(void){return "test";}
int main(void){
    legacy=1;gp_native_haze_prepare(1);assert(sets==0);legacy=0;
    u32(0x536024,0x1200);u32(0x514d38,0x1000);u16(0x1002,2);u32(0x1004,0x1100);u32(0x1100,0x1200);u32(0x1104,0x1300);
    memory[0x1210]=64;memory[0x1311]=51;memory[0x1312]=51;memory[0x504fdc]=1;
    u32(0x531314,0x2100);u32(0x212c,0x2200);u32(0x226c,12000);
    u32(0x53dfd4,195000);u32(0x53dfe8,175000);u32(0x53dff4,195000);u32(0x53dff8,195000);u32(0x53dffc,175000);
    u32(0x541d60,0x2000);u32(0x201a,12000);u16(0x53e05c,640);u16(0x53e05e,640);u32(0x5429d0,320);u32(0x5429d4,240);
    for(int i=0;i<3;i++)u16(0x53dea4+(i*3+i)*2,16384);
    gp_native_haze_prepare(1);assert(sets==1&&frame.region==0&&frame.camera_y==12000&&frame.colour[0]==64/255.f);
    /* Scene ownership comes from the rendered region; anchor from the player. */
    u32(0x536024,0x1300);gp_native_haze_prepare(1);assert(sets==2&&frame.region==1&&frame.colour[0]==0&&frame.colour[1]==51/255.f);
    memory[0x504fdc]=0;gp_native_haze_prepare(1);assert(sets==3&&frame.radial&&frame.density==0);memory[0x504fdc]=1;
    setenv("GP_HAZE_MODE","original",1);gp_native_haze_prepare(1);assert(sets==3);unsetenv("GP_HAZE_MODE");
    u32(0x536024,0x1400);gp_native_haze_prepare(1);assert(sets==3);u32(0x536024,0x1300);
    u32(0x514d38,1);gp_native_haze_prepare(1);assert(sets==3);
    u32(0x514d38,0x1000);u32(0x1308,524288);
    const uint32_t distances[]={195000,296736,780000,2097152,8388608};
    /* The camera matrix includes FOV/aspect scaling. Its projected depth is
     * not raw map distance. Raw configured radii ignore this scale entirely. */
    const double scales[]={.0625,.5213623,1,1.5};
    for(unsigned k=0;k<sizeof scales/sizeof *scales;k++)
    for(unsigned i=0;i<sizeof distances/sizeof *distances;i++){
        uint32_t far=distances[i],pf=(uint32_t)(far*scales[k]),fade=pf*175u/195u;
        u32(0x53dfd4,far);u32(0x53dfe8,far*175u/195u);u32(0x53dff4,far);u32(0x53dff8,pf);u32(0x53dffc,fade);ranges=(GPWorldDiagnostics){0};
        gp_native_haze_prepare(1);assert(frame.fade_end==far&&frame.fade_start==(float)(far*175u/195u)&&frame.radial);
        assert(frame.base_height==524288*.4f&&frame.ceiling==524288*.4f);
        ranges=(GPWorldDiagnostics){.atmosphere_active=1,.selected_far=far,.atmosphere_black=far-far/20};
        gp_native_haze_prepare(1);assert(frame.fade_end==ranges.atmosphere_black);
        ranges.selected_far=far+1;gp_native_haze_prepare(1);assert(frame.fade_end==far); /* Ignore stale settings. */
    }
    /* Real OEM pitch allowance changes city far/fade independently of the
     * dome. Visible radii must stay at camera setup's raw configured values. */
    u32(0x53dfd4,296736);u32(0x53dfe8,248352);
    ranges=(GPWorldDiagnostics){.atmosphere_active=1,.selected_far=296736,.atmosphere_black=276736};
    for(unsigned pitch=0;pitch<=150000;pitch+=1000){
        u32(0x53dff4,296736+pitch);u32(0x53dff0,248352+pitch*13/15);
        u32(0x53dff8,(296736+pitch)/2);u32(0x53dffc,(248352+pitch*13/15)/2);
        gp_native_haze_prepare(1);assert(frame.fade_start==248352&&frame.fade_end==276736);
    }
    u32(0x2016,42000);u32(0x2268,12000);u32(0x2270,17000);
    gp_native_haze_prepare(1);
    assert(frame.camera_from_player[0]==30000&&frame.camera_from_player[1]==0&&frame.camera_from_player[2]==-17000);
    assert(gp_native_distance_active());finished=1;assert(!gp_native_distance_active());finished=0;
    u32(0x531314,0);gp_native_haze_prepare(1);assert(!gp_native_distance_active());u32(0x531314,0x2100);
    gp_native_haze_prepare(1);
    /* Original average-depth rejection must not remove the near portion of a
     * large face. Pointer and indexed families share the same nearest test. */
    u32(0x53dff8,20000);u32(0x53dfe0,1000);u16(0x53e068,512);
    for(unsigned i=0;i<4;i++){u32(0x3000+i*4,0x4000+i*32);u16(0x3100+i*2,i);u32(0x4000+i*32+0x1a,(uint32_t)(i==0?8000:14000)<<16);}
    assert(gp_native_haze_keep_polygon(0x3000,4,0));assert(gp_native_haze_keep_polygon(0x3100,4,0x4000));
    u32(0x401a,10000u<<16);assert(!gp_native_haze_keep_polygon(0x3000,4,0));
    u32(0x401a,(uint32_t)(uint16_t)-1<<16);assert(gp_native_haze_keep_polygon(0x3000,4,0));
    active=0;assert(!gp_native_haze_keep_polygon(0x3000,4,0));active=1;
    finished=1;assert(!gp_native_haze_keep_polygon(0x3000,4,0));finished=0;
    assert(!gp_native_haze_keep_polygon(0xfffffff0,32,0));assert(!gp_native_haze_keep_polygon(0x3000,33,0));
    assert(!gp_native_haze_keep_polygon(0x3000,0,0));assert(!gp_native_haze_keep_polygon(0x3100,257,0x4000));
    u32(0x300c,0xfffffff0);assert(!gp_native_haze_keep_polygon(0x3000,4,0));
    u16(0x3106,65535);assert(!gp_native_haze_keep_polygon(0x3100,4,0xfffffff0));
    /* Scissor conservatively retains every ray crossing the layer, including
     * banked horizons and complete rejection of clear downward views. */
    for(int i=0;i<100;i++){
        gp_haze_frame f={.camera_y=20000,.base_height=157286,.fade_end=296736,.focal_x=640,.focal_y=640,.origin_x=320,.origin_y=240};
        double angle=i*.1;f.inverse[1]=sin(angle);f.inverse[4]=cos(angle);f.inverse[7]=(i%5-2)*.2;
        float bounds[4];int visible=gp_haze_screen_bounds(&f,640,480,bounds);
        for(int y=0;y<480;y+=7)for(int x=0;x<640;x+=7){
            double end=f.camera_y+f.fade_end*(f.inverse[1]*(x-320)/320.+f.inverse[4]*(240-y)/320.+f.inverse[7]);
            if(end>f.base_height+1)assert(visible&&x>=bounds[0]-.1&&x<=bounds[2]+.1&&y>=bounds[1]-.1&&y<=bounds[3]+.1);
        }
    }
    /* Independent numerical integration, including horizontal and crossing rays. */
    for(int i=0;i<2000;i++){
        double y=(i*137%160000)-40000,dy=(i*971%220000)-110000,d=150000;
        double sum=0;for(int n=0;n<4096;n++){double p=y+dy*(n+.5)/4096;sum+=fmax(0,fmin(1,p/65536));}
        double want=exp(-sum/4096*d/262144),got=gp_haze_transmittance(y,dy,d,65536,1./262144);
        assert(fabs(want-got)<1e-7);
    }
    assert(gp_haze_transmittance(65536,0,500000,65536,1./262144)<gp_haze_transmittance(1000,0,500000,65536,1./262144));
    assert(gp_haze_transmittance(-10000,0,500000,65536,1./262144)==1);
    /* Menu mode transitions must retain radial distance but never atmospheric
     * colour in Original/Off, including switching back from Atmospheric. */
    u32(0x53dff8,195000);u32(0x53dffc,175000);
    for(int repeat=0;repeat<2;repeat++)for(int mode=2;mode>=0;mode--){
        gp_native_haze_configure(mode);gp_native_haze_prepare(1);
        assert(frame.radial&&gp_native_distance_active());
        assert((frame.density>0)==(mode==2));
        assert(gp_native_haze_replaced()==(mode!=1));
    }
    puts("PASS scene colour ownership, invalid/unloaded scene, original/OFF gates, 2000 density integrals; five live draw-distance ranges and dome-relative height");
}
