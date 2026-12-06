#include "native_haze.h"
#include "engine_geometry.h"
#include "../world_options.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int read_at(const gp_engine_view *v,uint32_t p,void *out,size_t n){return p&&p<=UINT32_MAX-n&&v->read(v->context,p,out,n);}
static int word(const gp_engine_view *v,uint32_t p,uint32_t *out){return read_at(v,p,out,4);}
static int radial_frame;
static int haze_mode=2; /* 0 off, 1 original colour, 2 atmospheric colour */
void gp_native_haze_configure(int mode){if(mode>=0&&mode<=2)haze_mode=mode;}
int gp_native_distance_active(void){return radial_frame&&gp_render_haze_world_pending();}
int gp_native_haze_replaced(void){return haze_mode!=1&&gp_render_haze_active();}
int gp_native_haze_keep_polygon(uint32_t list,unsigned count,uint32_t base){
    gp_engine_view v;uint32_t far,bias;uint16_t scale;
    if(!gp_render_haze_world_pending()||!gp_native_engine_view(&v)||!count||count>(base?256u:32u)||
       !list||list>UINT32_MAX-count*(base?2u:4u)||!word(&v,0x53dff8,&far)||(int32_t)far<=0||
       !word(&v,0x53dfe0,&bias)||!read_at(&v,0x53e068,&scale,2)||!scale)return 0;
    int32_t nearest=32767;
    for(unsigned i=0;i<count;i++){
        uint32_t vertex,q;
        if(base){uint16_t index;if(!read_at(&v,list+i*2,&index,2)||base>UINT32_MAX-index*32u)return 0;vertex=base+index*32u;}
        else if(!word(&v,list+i*4,&vertex))return 0;
        if(!vertex||vertex>UINT32_MAX-0x1e||!word(&v,vertex+0x1a,&q))return 0;
        int32_t z=(int16_t)(q>>16);if(z<nearest)nearest=z;
    }
    /* Match OEM SAR8, including negative depths, without overflowing its product.
     * We change rejection only. Original lighting/fade still runs with its
     * centre clamped just inside far, avoiding negative visibility arithmetic. */
    int64_t product=(int64_t)nearest*scale;
    int64_t depth=product/256-(product<0&&product%256!=0)+(int32_t)bias;
    int keep=depth<(int32_t)far;
    if(keep&&getenv("GP_HAZE_TRACE")){
        static unsigned traces;
        if(traces++<8)fprintf(stderr,"[haze-cull] retained spanning face vertices=%u nearest=%lld far=%u indexed=%d\n",count,(long long)depth,far,!!base);
    }
    return keep;
}
void gp_native_haze_prepare(int world){
    gp_engine_view v;gp_render_phase phase;gp_haze_frame h={0};
    if(gp_render_is_legacy()&&!gp_render_legacy_effects_available())return;
    if(!world||!gp_native_engine_active()||!gp_native_engine_phase(&phase)||phase!=GP_RENDER_GAME||!gp_native_engine_view(&v))return;
    const char *mode=getenv("GP_HAZE_MODE");
    radial_frame=0;
    uint8_t enabled,rgb[3];uint32_t region,grid,table,eye;uint16_t count;int16_t m[9],fx,fy;int32_t pos[3],ox,oy;
    if((mode&&!strcmp(mode,"original"))||!read_at(&v,0x504fdc,&enabled,1))return;
    /* 471884 selects this exact GRD record for world rendering. Do not use
     * the player or detached camera's geometric region as a proxy. */
    if(!word(&v,0x536024,&region)||!region||!word(&v,0x514d38,&grid)||(grid&3)||grid>UINT32_MAX-8||
       !read_at(&v,grid+2,&count,2)||!count||count>128||!word(&v,grid+4,&table)||!table||table>UINT32_MAX-count*4u)return;
    unsigned index;for(index=0;index<count;index++){uint32_t p;if(!word(&v,table+index*4,&p))return;if(p==region)break;}
    if(index==count||region>UINT32_MAX-19||!read_at(&v,region+16,rgb,3)||
       !word(&v,0x541d60,&eye)||eye>UINT32_MAX-0x22||!read_at(&v,eye+0x16,pos,sizeof pos)||
       !read_at(&v,0x53dea4,m,sizeof m)||!read_at(&v,0x53e05c,&fx,2)||!read_at(&v,0x53e05e,&fy,2)||fx<=0||fy<=0||
       !read_at(&v,0x5429d0,&ox,4)||!read_at(&v,0x5429d4,&oy,4))return;
    double a[3][3],co[3][3];
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)a[i][j]=m[j*3+i]/16384.;
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)co[i][j]=a[(i+1)%3][(j+1)%3]*a[(i+2)%3][(j+2)%3]-a[(i+1)%3][(j+2)%3]*a[(i+2)%3][(j+1)%3];
    double det=a[0][0]*co[0][0]+a[0][1]*co[0][1]+a[0][2]*co[0][2];
    if(!isfinite(det)||fabs(det)<1e-8)return;
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)h.inverse[j*3+i]=(float)(co[j][i]/det);
    for(unsigned i=0;i<3;i++)h.colour[i]=rgb[i]/255.f;
    uint32_t player,transform;int32_t anchor[3];
    if(!word(&v,0x531314,&player)||!player||player>UINT32_MAX-0x30||!word(&v,player+0x2c,&transform)||!transform||transform>UINT32_MAX-0x74||!read_at(&v,transform+0x68,anchor,sizeof anchor))return;
    for(unsigned i=0;i<3;i++)h.camera_from_player[i]=(float)((double)pos[i]-anchor[i]);
    h.camera_y=pos[1];h.origin_x=ox;h.origin_y=oy;h.focal_x=fx;h.focal_y=fy;
    h.near_depth=v.near_depth;h.far_depth=v.far_depth;h.region=index;
    uint32_t top=0,far=0,fade=0;
    word(&v,region+8,&top);
    if(top<65536||top>8388608)top=327680;
    /* Elevated atmosphere: clear lower 40%, full density at 80% of dome height. */
    h.base_height=top*.4f;h.ceiling=top*.4f;h.density=enabled&&haze_mode==2?1.f/262144:0;
    /* 49279C adds a pitch-dependent allowance to 53DFF0/4 for city
     * submission. Dome rendering restores the unadjusted 53DFE8/D4 values.
     * Using the city allowance as a visible radius made dome tiles disappear
     * before fading, and made the radius change on pitch alone. These original
     * camera-setup values are already the configured raw world-unit ranges. */
    if(word(&v,0x53dfd4,&far)&&word(&v,0x53dfe8,&fade)&&
       far>0&&far<=8388608&&fade<far){
        h.fade_end=far;h.fade_start=fade;h.radial=1;
        GPWorldDiagnostics range=gp_world_options_diagnostics();
        if(range.atmosphere_active&&range.selected_far==far&&range.atmosphere_black>fade&&range.atmosphere_black<=far)
            h.fade_end=range.atmosphere_black;
    }
    if(!h.radial)return;
    if(!gp_render_haze_set(&h)){fprintf(stderr,"[haze] %s\n",gp_render_error());abort();}
    radial_frame=1;
    if(getenv("GP_HAZE_TRACE")){
        static unsigned last=~0u;static unsigned frames;
        if(last!=index||frames++<3){fprintf(stderr,"[haze] dome=%u rgb=%u,%u,%u camera=%d,%d,%d base=%.0f full=%.0f fade=%.0f..%.0f density=%g player=%d,%d,%d radial=1\n",index,rgb[0],rgb[1],rgb[2],pos[0],pos[1],pos[2],h.base_height,h.base_height+h.ceiling,h.fade_start,h.fade_end,h.density,anchor[0],anchor[1],anchor[2]);last=index;}
    }
}
