/* Remastered effects (docs/WEAPON-EFFECTS.md), [Graphics] Effects.
 *
 * The original draws each weapon effect as a small textured shape: a
 * three-sided tracer needle, crossed quads, billboards and flipbook frames.
 * This module recognises those shapes as the engine draws them, by archive
 * location (weapon_fx_catalog.h), and draws an animated 3D mesh authored in
 * Blender (weapon_fx_assets.h) at the same transform, in the same place in the
 * draw order, while the original shape's own packets are held back. The
 * engine still decides when and where every effect appears.
 *
 * Around those events the module keeps a little of its own (the aftermath,
 * below): sparks thrown from a hit, embers out of an explosion, a hot spot
 * left on the surface, an afterglow, and a ribbon that joins the glows a
 * missile leaves behind. They start from an engine effect, live for a second
 * or two on the game clock and touch nothing in the game. At the medium level
 * each effect also names a light, which the renderer casts on the world
 * already drawn (gp_render_fx_lights), and its hot layers drive the bloom
 * harder. Low is everything here that every renderer can draw. */
#include "weapon_fx.h"
#include "weapon_fx_assets.h"
#include "weapon_fx_catalog.h"
#include "engine_geometry.h"
#include "native_render.h"
#include "win32hle.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { MAX_VERTICES=GP_WEAPON_FX_MAX_VERTICES, MAX_INDICES=GP_WEAPON_FX_MAX_INDICES, INSTANCES=160 };
typedef struct {
    uint32_t model,last_tick,frame_tick,seed,serial;
    uint16_t first_scale,last_scale;
    uint8_t kind,frame,used,fresh; /* fresh: first drawn by this call of track() */
    float frame_ms;
    /* Where the engine last put it and how fast it is moving it, in world
     * units per millisecond of game clock (see drift()). */
    int32_t origin[3];uint32_t origin_tick;float vel[3];uint8_t placed;
} instance;
/* What the engine's camera is in this frame: where it is, its matrix (world
 * to camera, with the field of view in its columns) and the projection. */
typedef struct {
    int ok;int32_t eye[3];float c[9];
    float near_z,far_z,focal_x,focal_y,origin_x,origin_y,depth_k;
} view_state;
typedef struct {
    float a[9],t[3];     /* camera = t + v . a (v in mesh units) */
    float eye[3];        /* camera position in mesh units */
    float near_z,far_z,focal_x,focal_y,origin_x,origin_y,depth_k;
} placement;
/* A round layer is drawn from the version of its mesh that suits its radius on
 * screen, in pixels (docs/WEAPON-EFFECTS.md#detail). */
enum { NEAR_PIXELS=96, MIDDLE_PIXELS=20 };
/* The aftermath (docs/WEAPON-EFFECTS.md#aftermath). World units are the
 * engine's. +Y is up: hovering over Mission 1's pad the craft's muzzle flash
 * is at Y 35,475 and its shots strike the pad below at Y 24,465, where the
 * hit's normal is +Y (GP_WEAPON_FX_TRACE=2, 13 December 2026). So things fall
 * towards -Y (GRAVITY_Y). Speeds are per millisecond of game clock. */
enum { PARTICLES=384, EVENTS=24, BEADS=96, FLAMES=12, MOTES=48, LIGHTS=48, BATCH_VERTICES=6144, BATCH_INDICES=9216 };
enum { P_FREE, P_SPARK, P_EMBER, P_HOTSPOT, P_AFTERGLOW };
#define GRAVITY_Y -1.f
#define RIBBON_REACH 22000.f /* trail glows are dropped about 9,375 units apart */
#define SPRITE_HALF 3323.f   /* half-width of a camera-facing sprite at scale 256 */
/* The launch haze starts at scale 124; in a Firestreak's explosion the same
 * shape starts at 764 and 1,100. A Firestreak drops its trail glows at scale
 * 164 and its explosion throws the same glow at 20 (GP_WEAPON_FX_TRACE=2,
 * 13 December 2026). */
enum { EXPLOSION_HAZE_SCALE=300, TRAIL_GLOW_SCALE=100 };
/* GpHazebom is a quad of half-width 2,001 (measured with GP_WEAPON_FX_TRACE=3
 * at scale 1,200, 13 December 2026); the impact dome stands for one of 3,012. */
#define BURST_HAZE_SIZE .664f
/* The shock ring seen from near its own plane: below this sine of the angle
 * between the view and the plane it is flattened to SHOCK_EDGE_DEPTH of its
 * depth and dimmed to SHOCK_EDGE_LEVEL of its light at edge-on. */
#define SHOCK_GRAZE .5f
#define SHOCK_EDGE_DEPTH .12f
#define SHOCK_EDGE_LEVEL .12f
typedef struct {
    double pos[3];float vel[3],normal[3];
    float size,heat,gravity,drag;
    uint32_t born,seed;uint16_t life;uint8_t kind,palette;
} particle;
typedef struct { int32_t origin[3];uint32_t tick;uint8_t kind; } event;
/* palette: its colour. line: which missile's trail it belongs to (the
 * variant of its engine glow), so two kinds of missile never share a ribbon. */
typedef struct { int32_t origin[3];float size,heat;uint32_t serial;uint8_t palette,line; } bead;
/* A glowing bit the engine is throwing: it gets a tail (see aftermath()). */
typedef struct { int32_t origin[3];float vel[3],size,heat;uint8_t palette; } mote;
typedef struct { float cam[3],radius,rgb[3],score; } light;
static struct {
    int enabled,level,trace,world_open,suppressing;
    int detail; /* GP_WEAPON_FX_DETAIL: 0, 1 or 2 for every layer; -1 picks by size */
    unsigned depth,suppress_depth;
    uint32_t serial;
    instance instances[INSTANCES];
    gp_weapon_fx_stats stats;
    gp_render_vertex vertices[MAX_VERTICES+MAX_INDICES];
    uint32_t indices[MAX_INDICES*2];
    float cam[MAX_VERTICES][3];
    uint8_t rgb[MAX_VERTICES][3];
    /* The palettes under the game's Gamma Correction level (10 is Normal). */
    unsigned gamma_level;
    uint8_t adjusted[GP_FX_PALETTES][256][3];
    uint64_t traced_ns;  /* time spent replacing, counted only while tracing */
    uint64_t detail_layers[GP_FX_DETAILS]; /* layers drawn at each detail */
    /* Aftermath and lights. */
    view_state view;     /* the camera of this frame, once an effect or the aftermath read it */
    particle particles[PARTICLES];unsigned particle_next,live;
    event events[EVENTS];unsigned event_next;
    bead beads[BEADS],flames[FLAMES];unsigned bead_count,flame_count;
    mote motes[MOTES];unsigned mote_count;
    light lights[LIGHTS];unsigned light_count;
    uint32_t aftermath_tick;
    gp_render_vertex batch_vertices[BATCH_VERTICES];uint32_t batch_indices[BATCH_INDICES];
    unsigned batch_nv,batch_ni;float batch_bloom;int batch_failed;
} fx;

static int read_bytes(uint32_t address,void *out,size_t n){
    return address && address<=UINT32_MAX-n && hle_vm_read_owned(address,out,n);
}
static int word(uint32_t address,uint32_t *out){
    uint8_t b[4];if(!read_bytes(address,b,4))return 0;
    *out=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
    return 1;
}
static uint32_t hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
static float unit(uint32_t x){return (float)(hash(x)>>8)/16777216.f;}

/* Measurement aid (GP_WEAPON_FX_TRACE=3): what the engine drew for the shape being replaced. */
static struct { int open,mine_set;unsigned packets;float box[4],uv[4],visibility,unit_px,centre[2],mine[4],eye_distance,layer_radius;uint8_t rgba[4],fog[3];int blend,kind,scale; } seen;
static void observe(const gp_render_material *material,const gp_render_vertex *v,size_t n,float visibility,const uint8_t fog[3]);
void gp_weapon_fx_configure(int level){
    fx.level=level<0?0:level>2?2:level;fx.enabled=fx.level>0;
    const char *t=getenv("GP_WEAPON_FX_TRACE");fx.trace=t?atoi(t):0;
    const char *d=getenv("GP_WEAPON_FX_DETAIL");
    fx.detail=d&&d[0]>='0'&&d[0]<'0'+GP_FX_DETAILS&&!d[1]?d[0]-'0':-1;
    gp_render_observe_suppressed(fx.trace>2?observe:NULL);
    memset(fx.instances,0,sizeof fx.instances);
    memset(fx.particles,0,sizeof fx.particles);memset(fx.events,0,sizeof fx.events);
    fx.live=fx.bead_count=fx.flame_count=fx.mote_count=fx.light_count=0;fx.aftermath_tick=0;
    gp_render_fx_glare_enable(fx.level>1);gp_render_fx_lights_enable(fx.level>1);
}
int gp_weapon_fx_enabled(void){return fx.enabled;}
int gp_weapon_fx_level(void){return fx.level;}
int gp_weapon_fx_lights(void){return fx.level>1&&gp_render_fx_lights_available();}
void gp_weapon_fx_stats_read(gp_weapon_fx_stats *out){if(out)*out=fx.stats;}
static void observe(const gp_render_material *material,const gp_render_vertex *v,size_t n,float visibility,const uint8_t fog[3]){
    if(!seen.open)return;
    for(size_t i=0;i<n;i++){
        if(!seen.packets&&!i){seen.box[0]=seen.box[2]=v->x;seen.box[1]=seen.box[3]=v->y;seen.uv[0]=seen.uv[2]=v->u;seen.uv[1]=seen.uv[3]=v->v;}
        if(v[i].x<seen.box[0])seen.box[0]=v[i].x;
        if(v[i].x>seen.box[2])seen.box[2]=v[i].x;
        if(v[i].y<seen.box[1])seen.box[1]=v[i].y;
        if(v[i].y>seen.box[3])seen.box[3]=v[i].y;
        if(v[i].u<seen.uv[0])seen.uv[0]=v[i].u;
        if(v[i].u>seen.uv[2])seen.uv[2]=v[i].u;
        if(v[i].v<seen.uv[1])seen.uv[1]=v[i].v;
        if(v[i].v>seen.uv[3])seen.uv[3]=v[i].v;
    }
    if(!seen.packets){memcpy(seen.rgba,v->rgba,4);memcpy(seen.fog,fog,3);seen.visibility=visibility;seen.blend=material->blend;}
    seen.packets++;
}
static void release(void){
    if(fx.suppressing){gp_render_suppress_draws(0);fx.suppressing=0;}
    if(seen.open){
        seen.open=0;
        fprintf(stderr,"[weapon-fx-seen] kind=%d scale=%d packets=%u box=%.1f,%.1f,%.1f,%.1f uv=%.3f,%.3f,%.3f,%.3f rgba=%u,%u,%u,%u blend=%d visibility=%.3f fog=%u,%u,%u centre=%.1f,%.1f unit_px=%.5f mine=%.1f,%.1f,%.1f,%.1f eye=%.0f radius=%.0f\n",
                seen.kind,seen.scale,seen.packets,seen.box[0],seen.box[1],seen.box[2],seen.box[3],seen.uv[0],seen.uv[1],seen.uv[2],seen.uv[3],
                seen.rgba[0],seen.rgba[1],seen.rgba[2],seen.rgba[3],seen.blend,seen.visibility,seen.fog[0],seen.fog[1],seen.fog[2],seen.centre[0],seen.centre[1],seen.unit_px,
                seen.mine[0],seen.mine[1],seen.mine[2],seen.mine[3],seen.eye_distance,seen.layer_radius);
    }
}
/* The original effect textures take the Gamma Correction setting through
 * their palettes, each colour raised to 1 / (level * 0.1 + 0.01) as the
 * original loader does. The replacement's colours follow the same curve. */
static void gamma_update(void){
    uint8_t level=10;
    if(!read_bytes(0x504fdf,&level,1)||level<6||level>20)level=10;
    if(level==fx.gamma_level)return;
    fx.gamma_level=level;
    if(level==10)return;
    const float power=1.f/((float)level*.1f+.01f);
    uint8_t curve[256];
    for(unsigned i=0;i<256;i++)curve[i]=(uint8_t)(255.f*powf((float)i/255.f,power)+.5f);
    for(unsigned id=0;id<GP_FX_PALETTES;id++)for(unsigned i=0;i<256;i++)for(unsigned c=0;c<3;c++)
        fx.adjusted[id][i][c]=curve[gp_fx_palettes[id][i][c]];
    if(fx.trace)fprintf(stderr,"[weapon-fx] palettes follow Gamma Correction level %u\n",(unsigned)level);
}
static void aftermath(void);
/* A new mission, a loaded game or a long gap: the game clock jumps and no
 * aftermath carries over. Checked before the frame's effects start new ones. */
static void aftermath_clock(void){
    uint32_t tick=0;
    if(!word(0x509e90,&tick))return;
    if(tick<fx.aftermath_tick||tick-fx.aftermath_tick>1500){
        if(fx.live){memset(fx.particles,0,sizeof fx.particles);fx.live=0;}
        memset(fx.events,0,sizeof fx.events);
        fx.aftermath_tick=tick;
    }
}
void gp_weapon_fx_frame_begin(int game_phase){
    release();fx.world_open=!!game_phase;fx.depth=0;
    fx.view.ok=0;fx.bead_count=fx.flame_count=fx.mote_count=fx.light_count=0;
    if(game_phase&&fx.enabled){gamma_update();aftermath_clock();}
}
void gp_weapon_fx_world_complete(void){
    release();
    if(fx.world_open&&fx.enabled){
        struct timespec t0={0},t1={0};
        if(fx.trace)clock_gettime(CLOCK_MONOTONIC,&t0);
        aftermath();
        if(fx.trace){
            clock_gettime(CLOCK_MONOTONIC,&t1);
            fx.traced_ns+=(uint64_t)((int64_t)(t1.tv_sec-t0.tv_sec)*1000000000+(t1.tv_nsec-t0.tv_nsec));
        }
    }
    fx.world_open=0;
    if(fx.trace){
        static uint64_t reported;
        if(fx.stats.effects>=reported+2000){
            reported=fx.stats.effects;
            fprintf(stderr,"[weapon-fx] replaced=%llu triangles=%llu cpu=%.1f us each by-kind",(unsigned long long)fx.stats.effects,
                    (unsigned long long)fx.stats.triangles,fx.stats.effects?(double)fx.traced_ns/1000./(double)fx.stats.effects:0.);
            for(unsigned i=0;i<GP_FX_KINDS;i++)fprintf(stderr," %llu",(unsigned long long)fx.stats.kinds[i]);
            fprintf(stderr," layers-by-detail");
            for(unsigned i=0;i<GP_FX_DETAILS;i++)fprintf(stderr," %llu",(unsigned long long)fx.detail_layers[i]);
            fprintf(stderr," particles=%llu ribbons=%llu lights=%llu level=%d\n",(unsigned long long)fx.stats.particles,
                    (unsigned long long)fx.stats.ribbons,(unsigned long long)fx.stats.lights,fx.level);
        }
    }
}

/* Where a loaded shape came from: its archive location and byte size, from the
 * small header the loader keeps in front of its data. */
static int locate(uint32_t record,uint32_t *location,uint32_t *bytes){
    uint32_t payload=0,capacity=0,padding=0;
    if(!word(record+0x14,&payload)||payload<=40||!word(payload-24,&capacity)||!word(payload-20,&padding)||
       padding>capacity||!word(payload-12,location))return 0;
    *bytes=capacity-padding;return 1;
}
static const gp_weapon_fx_source *identify(uint32_t record){
    uint32_t location=0,bytes=0;
    return locate(record,&location,&bytes)?gp_weapon_fx_match(location,bytes):NULL;
}
/* Discovery aid (GP_WEAPON_FX_TRACE=4): name every shape the world pass draws
 * that the catalogue does not hold, by archive location, the first time it is
 * drawn and again whenever it returns after two seconds of game clock without
 * a draw. Scenery prints once; an effect prints with every burst, which is how
 * the shapes of a weapon not yet catalogued are found
 * (docs/WEAPON-EFFECTS.md#diagnostics). Draws nothing. */
enum { UNKNOWN_SLOTS=4096, UNKNOWN_GAP_MS=2000 };
static struct { uint32_t location,last_tick,draws; } unknown[UNKNOWN_SLOTS];
static void trace_unknown(uint32_t record){
    uint32_t location=0,bytes=0,tick=0,transform=0,model=0,parent=0,slot=0;uint16_t scale=0,flags=0;int32_t o[3]={0};
    if(!locate(record,&location,&bytes)||!location)return;
    word(0x509e90,&tick);
    unsigned i=hash(location)%UNKNOWN_SLOTS,probes=0;
    while(unknown[i].location&&unknown[i].location!=location&&++probes<UNKNOWN_SLOTS)i=(i+1)%UNKNOWN_SLOTS;
    if(probes==UNKNOWN_SLOTS)return;
    const int first=!unknown[i].location,back=!first&&(tick<unknown[i].last_tick||tick-unknown[i].last_tick>=UNKNOWN_GAP_MS);
    unknown[i].location=location;unknown[i].last_tick=tick;unknown[i].draws++;
    if(!first&&!back)return;
    word(record+0x18,&transform);word(record+0x1c,&model);read_bytes(record+2,&flags,2);
    if(transform){read_bytes(transform+0x16,o,12);read_bytes(transform+0x4a,&scale,2);}
    /* The model this one is a part of, as a resource number (see missile_glow). */
    if(model&&word(model+0x0c,&parent)&&parent&&word(parent+0x28,&slot)&&slot>=0x50def0)slot=(slot-0x50def0)/4;else slot=0;
    fprintf(stderr,"[weapon-fx-shape] %s tick=%u location=%08x bytes=%u depth=%u flags=%04x scale=%u parent=%u draws=%u origin=%d,%d,%d\n",
            first?"new":"again",tick,location,bytes,fx.depth,flags,scale,slot,unknown[i].draws,o[0],o[1],o[2]);
}
static void trace_source(uint32_t record,const gp_weapon_fx_source *source){
    uint32_t tick=0,transform=0,model=0;uint16_t scale=0,flags=0;int32_t o[3]={0};int16_t b[9]={0};
    word(0x509e90,&tick);word(record+0x18,&transform);word(record+0x1c,&model);read_bytes(record+2,&flags,2);
    if(transform){read_bytes(transform,b,18);read_bytes(transform+0x16,o,12);read_bytes(transform+0x4a,&scale,2);}
    fprintf(stderr,"[weapon-fx-draw] tick=%u kind=%u variant=%u frame=%u depth=%u model=%08x flags=%04x scale=%u origin=%d,%d,%d basis=%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
        tick,source->kind,source->variant,source->frame,fx.depth,model,flags,scale,o[0],o[1],o[2],b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7],b[8]);
}

/* One timing record per live effect, keyed by the engine's model. The engine
 * recycles models, so a record restarts when its animation runs backwards. */
static instance *track(uint32_t model,const gp_weapon_fx_source *source,uint32_t tick,uint16_t scale,float frame_ms){
    instance *found=NULL,*oldest=&fx.instances[0];
    for(unsigned i=0;i<INSTANCES;i++){
        instance *it=&fx.instances[i];
        if(it->used&&it->model==model&&it->kind==source->kind){found=it;break;}
        if(!it->used||(oldest->used&&it->last_tick<oldest->last_tick))oldest=it;
    }
    const int sequence=source->frames>1;
    if(found){
        const int restarted=tick-found->last_tick>400||tick<found->last_tick||
            (sequence?source->frame<found->frame:scale>found->last_scale+1);
        if(restarted)found->used=0;
    }
    if(!found||!found->used){
        instance *it=found?found:oldest;
        memset(it,0,sizeof *it);
        it->used=1;it->fresh=1;it->model=model;it->kind=source->kind;it->serial=++fx.serial;it->seed=hash(model^(fx.serial*0x9e3779b9u));
        it->first_scale=scale?scale:1;it->frame=source->frame;it->frame_tick=tick;it->frame_ms=frame_ms;
        found=it;
    }
    if(sequence&&source->frame!=found->frame){
        const uint32_t held=tick-found->frame_tick;
        if(held>=8&&held<=400&&source->frame==found->frame+1)found->frame_ms=(float)held;
        found->frame=source->frame;found->frame_tick=tick;
    }
    found->last_tick=tick;found->last_scale=scale;
    return found;
}
/* How fast the engine is moving an effect: from where it stood at the last
 * game step. Kept while the clock stands still, so a paused picture keeps
 * its tails. */
static void drift(instance *it,const int32_t origin[3],uint32_t tick){
    if(it->placed&&tick!=it->origin_tick){
        const uint32_t dt=tick-it->origin_tick;
        if(tick>it->origin_tick&&dt<=100)for(unsigned k=0;k<3;k++)it->vel[k]=(float)(origin[k]-it->origin[k])/(float)dt;
        else it->vel[0]=it->vel[1]=it->vel[2]=0;
    }
    if(!it->placed||tick!=it->origin_tick){memcpy(it->origin,origin,sizeof it->origin);it->origin_tick=tick;it->placed=1;}
}

static int view_read(view_state *v){
    gp_render_phase phase;gp_engine_view view;uint32_t eye=0,x=0,y=0;
    int16_t matrix[9],focal[2];
    v->ok=0;
    if(!gp_native_engine_active()||!gp_native_engine_phase(&phase)||phase!=GP_RENDER_GAME||
       !gp_native_engine_view(&view)||!word(0x541d60,&eye)||!eye||
       !read_bytes(eye+0x16,v->eye,sizeof v->eye)||!read_bytes(0x53dea4,matrix,sizeof matrix)||
       !read_bytes(0x53e05c,focal,sizeof focal)||!word(0x5429d0,&x)||!word(0x5429d4,&y)||
       focal[0]<=0||focal[1]<=0||!(view.near_depth>0)||!(view.far_depth>view.near_depth))return 0;
    for(unsigned i=0;i<9;i++)v->c[i]=matrix[i]/16384.f;
    v->near_z=view.near_depth*16.f;v->far_z=view.far_depth*16.f;
    v->focal_x=focal[0];v->focal_y=focal[1];v->origin_x=(float)(int32_t)x;v->origin_y=(float)(int32_t)y;
    v->depth_k=view.far_depth/(view.far_depth-view.near_depth);
    v->ok=1;return 1;
}
static int camera(placement *p,const int32_t origin[3],const float local[9],float scale){
    view_state v;
    if(!view_read(&v))return 0;
    const int32_t *position=v.eye;const float *c=v.c;
    /* camera[i] = sum_j (world[j] - position[j]) * c[j*3+i]; world = origin + v . local. */
    for(unsigned i=0;i<3;i++){
        p->t[i]=0;
        for(unsigned j=0;j<3;j++)p->t[i]+=((float)origin[j]-(float)position[j])*c[j*3+i];
        for(unsigned k=0;k<3;k++){
            float sum=0;
            for(unsigned j=0;j<3;j++)sum+=local[k*3+j]*c[j*3+i];
            p->a[k*3+i]=sum*scale;
        }
    }
    /* The camera's place in mesh units, taken in world space: the engine's
     * camera matrix carries the field of view, so it is not a rotation and
     * cannot be inverted by its transpose. */
    for(unsigned k=0;k<3;k++){
        float sum=0;
        for(unsigned j=0;j<3;j++)sum+=((float)position[j]-(float)origin[j])*local[k*3+j];
        p->eye[k]=scale>0?sum/scale:0;
    }
    p->near_z=v.near_z;p->far_z=v.far_z;
    p->focal_x=v.focal_x;p->focal_y=v.focal_y;p->origin_x=v.origin_x;p->origin_y=v.origin_y;
    p->depth_k=v.depth_k;
    for(unsigned i=0;i<9;i++)if(!isfinite(p->a[i]))return 0;
    if(!isfinite(p->t[0])||!isfinite(p->t[1])||!isfinite(p->t[2]))return 0;
    fx.view=v;
    return 1;
}
static void project(const placement *p,const float cam[3],gp_render_vertex *v){
    const float inverse=1.f/cam[2];
    v->x=p->origin_x+p->focal_x*cam[0]*inverse*.5f;
    v->y=p->origin_y-p->focal_y*cam[1]*inverse*.5f;
    const float depth=p->depth_k*(1.f-p->near_z*inverse);
    v->depth=depth<0?0:depth>1?1:depth;
    v->reciprocal_w=16.f*inverse;v->u=v->v=0;v->rgba[3]=255;
}
static float lerp(float a,float b,float t){return a+(b-a)*t;}

/* Shade, place and submit one layer. Returns 0 only on a renderer failure.
 *
 * The work is kept to what reaches the screen (docs/WEAPON-EFFECTS.md#cost):
 * a vertex with no heat or facing away is black and is not shaded further, a
 * triangle with three black corners is dropped, and only the vertices of the
 * triangles that are kept are moved into camera space, projected and sent. */
static int emit(const gp_fx_asset *asset,const gp_fx_layer *layer,const placement *p,float progress,int snap,int palette,float level_scale){
    const unsigned frames=asset->frames,count=layer->vertices;
    if(count>MAX_VERTICES||layer->triangles*3u>MAX_INDICES)return 1;
    float at=asset->loop?progress*frames:progress*(frames-1);
    unsigned f0=(unsigned)floorf(at),f1;float mix=at-floorf(at);
    if(asset->loop){f0%=frames;f1=(f0+1)%frames;}
    else{if(f0>=frames-1){f0=frames-1;mix=0;}f1=f0+1<frames?f0+1:f0;}
    if(snap){mix=0;f1=f0;}
    const int16_t *p0=layer->positions+(size_t)f0*count*3,*p1=layer->positions+(size_t)f1*count*3;
    const uint8_t *h0=layer->heat+(size_t)f0*count,*h1=layer->heat+(size_t)f1*count;
    const int8_t *n0=layer->normals?layer->normals+(size_t)f0*count*3:NULL,*n1=layer->normals?layer->normals+(size_t)f1*count*3:NULL;
    const uint8_t (*table)[3]=fx.gamma_level==10||!fx.gamma_level?gp_fx_palettes[palette]:fx.adjusted[palette];
    /* Entry 0 is black in every palette but the tracers', whose ramps start at
     * the original's dark tail colour. Where it is black, so is a vertex
     * without heat, whatever it faces. */
    const int cold_is_black=!(table[0][0]|table[0][1]|table[0][2]);
    /* A camera inside a glow sees its far wall: light both sides there, so the
     * glow washes over the view as the original billboard did. */
    const float away[3]={p->eye[0]-layer->centre[0],p->eye[1]-layer->centre[1],p->eye[2]-layer->centre[2]};
    const int within=!(layer->flags&GP_FX_LAYER_OUTSIDE)&&away[0]*away[0]+away[1]*away[1]+away[2]*away[2]<layer->radius*layer->radius;
    /* An orb turns its +Z pole to the viewer: the mesh has a vertex there, so
     * the brightest point of a glow is a vertex and not the average of a
     * triangle's corners. turn[] holds where the mesh axes go. */
    float turn[9];const float distance=sqrtf(away[0]*away[0]+away[1]*away[1]+away[2]*away[2]);
    const int facing_viewer=(layer->shade==GP_FX_SHADE_ORB||(layer->flags&GP_FX_LAYER_BILLBOARD))&&distance>1e-3f;
    if(facing_viewer){
        float *x=turn,*y=turn+3,*z=turn+6;
        for(unsigned k=0;k<3;k++)z[k]=away[k]/distance;
        x[0]=z[2];x[1]=0;x[2]=-z[0];                   /* (0,1,0) x z */
        float length=sqrtf(x[0]*x[0]+x[2]*x[2]);
        if(length<1e-3f){x[0]=0;x[1]=-z[2];x[2]=z[1];length=sqrtf(x[1]*x[1]+x[2]*x[2]);} /* (1,0,0) x z */
        for(unsigned k=0;k<3;k++)x[k]/=length;
        y[0]=z[1]*x[2]-z[2]*x[1];y[1]=z[2]*x[0]-z[0]*x[2];y[2]=z[0]*x[1]-z[1]*x[0];
    }
    const int shade=layer->shade,radial=layer->flags&GP_FX_LAYER_RADIAL,fade=layer->flags&GP_FX_LAYER_FADE;
    const float gain=layer->gain*level_scale,power=layer->power,floor_level=layer->floor,scale=layer->scale;
    /* Per vertex: 0 its place is in mesh units, 1 in camera space, 2 it is in
     * the packet, at slot[]. */
    static uint8_t state[MAX_VERTICES];static uint16_t slot[MAX_VERTICES];
    unsigned lit=0;
    for(unsigned i=0;i<count;i++){
        float v[3]={lerp(p0[i*3],p1[i*3],mix)*scale,lerp(p0[i*3+1],p1[i*3+1],mix)*scale,lerp(p0[i*3+2],p1[i*3+2],mix)*scale};
        if(facing_viewer){
            const float l[3]={v[0]-layer->centre[0],v[1]-layer->centre[1],v[2]-layer->centre[2]};
            for(unsigned k=0;k<3;k++)v[k]=layer->centre[k]+l[0]*turn[k]+l[1]*turn[3+k]+l[2]*turn[6+k];
        }
        fx.cam[i][0]=v[0];fx.cam[i][1]=v[1];fx.cam[i][2]=v[2];state[i]=0;
        uint8_t *rgb=fx.rgb[i];rgb[0]=rgb[1]=rgb[2]=0;
        const float heat=lerp(h0[i],h1[i],mix);
        if(cold_is_black&&heat<.5f)continue;
        float fall=1;
        if(shade!=GP_FX_SHADE_FLAT){
            float n[3];
            if(shade==GP_FX_SHADE_NORMAL){for(unsigned k=0;k<3;k++)n[k]=lerp(n0[i*3+k],n1[i*3+k],mix);}
            else{
                for(unsigned k=0;k<3;k++)n[k]=v[k]-layer->centre[k];
                if(shade==GP_FX_SHADE_AXIS)n[2]=0;
            }
            const float e[3]={p->eye[0]-v[0],p->eye[1]-v[1],p->eye[2]-v[2]};
            float dot=n[0]*e[0]+n[1]*e[1]+n[2]*e[2];
            if(within&&dot<0)dot=-dot;
            if(!(dot>0))continue;
            const float lengths=(n[0]*n[0]+n[1]*n[1]+n[2]*n[2])*(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]);
            if(!(lengths>0))continue;
            if(radial){
                /* One minus the sine of the angle between normal and view. */
                float cosine2=dot*dot/lengths;if(cosine2>1)cosine2=1;
                fall=1.f-sqrtf(1.f-cosine2);
                if(power!=1.f)fall=powf(fall,power);
            }else{
                float facing=dot/sqrtf(lengths);if(facing>1)facing=1;
                fall=floor_level+(1.f-floor_level)*(power==1.f?facing:powf(facing,power));
            }
            if(!(fall>0))continue;
        }
        const uint8_t *c=table[(unsigned)((fade?heat:heat*fall)+.5f)];
        const float level=fade?gain*fall:gain;
        for(unsigned k=0;k<3;k++){const float value=c[k]*level;rgb[k]=(uint8_t)(value<0?0:value>255?255:value+.5f);}
        lit|=rgb[0]|rgb[1]|rgb[2];
    }
    if(!lit)return 1;
    /* Vertices in front of the near plane are projected once; triangles that
     * cross it are cut, with their colours, into one or two new triangles. */
    unsigned vertices=0,indices=0;
    for(unsigned t=0;t<layer->triangles;t++){
        const uint16_t *tri=layer->indices+t*3;
        const unsigned a=tri[0],b=tri[1],c=tri[2];
        if(!(fx.rgb[a][0]|fx.rgb[a][1]|fx.rgb[a][2]|fx.rgb[b][0]|fx.rgb[b][1]|fx.rgb[b][2]|fx.rgb[c][0]|fx.rgb[c][1]|fx.rgb[c][2]))continue;
        const unsigned id[3]={a,b,c};unsigned inside=0;
        for(unsigned k=0;k<3;k++){
            float *cam=fx.cam[id[k]];
            if(!state[id[k]]){
                const float v0=cam[0],v1=cam[1],v2=cam[2];
                for(unsigned q=0;q<3;q++)cam[q]=p->t[q]+v0*p->a[q]+v1*p->a[3+q]+v2*p->a[6+q];
                state[id[k]]=1;
            }
            inside+=cam[2]>=p->near_z;
        }
        if(!inside)continue;
        if(fx.cam[a][2]>p->far_z&&fx.cam[b][2]>p->far_z&&fx.cam[c][2]>p->far_z)continue;
        if(inside==3){
            for(unsigned k=0;k<3;k++){
                const unsigned i=id[k];
                if(state[i]!=2){
                    gp_render_vertex *v=&fx.vertices[vertices];
                    project(p,fx.cam[i],v);v->rgba[0]=fx.rgb[i][0];v->rgba[1]=fx.rgb[i][1];v->rgba[2]=fx.rgb[i][2];
                    slot[i]=(uint16_t)vertices++;state[i]=2;
                }
                fx.indices[indices++]=slot[i];
            }
            continue;
        }
        float poly[4][6];unsigned used=0;
        for(unsigned k=0;k<3;k++){
            const unsigned i0=id[k],i1=id[(k+1)%3];
            const int in0=fx.cam[i0][2]>=p->near_z,in1=fx.cam[i1][2]>=p->near_z;
            if(in0){for(unsigned q=0;q<3;q++){poly[used][q]=fx.cam[i0][q];poly[used][3+q]=fx.rgb[i0][q];}used++;}
            if(in0!=in1){
                const float s=(p->near_z-fx.cam[i0][2])/(fx.cam[i1][2]-fx.cam[i0][2]);
                for(unsigned q=0;q<3;q++){poly[used][q]=lerp(fx.cam[i0][q],fx.cam[i1][q],s);poly[used][3+q]=lerp(fx.rgb[i0][q],fx.rgb[i1][q],s);}
                poly[used][2]=p->near_z;used++;
            }
        }
        if(used<3||vertices+used>MAX_VERTICES+MAX_INDICES||indices+6>MAX_INDICES*2)continue;
        for(unsigned k=0;k<used;k++){
            gp_render_vertex *v=&fx.vertices[vertices+k];
            project(p,poly[k],v);
            for(unsigned q=0;q<3;q++){const float value=poly[k][3+q];v->rgba[q]=(uint8_t)(value<0?0:value>255?255:value+.5f);}
        }
        for(unsigned k=1;k+1<used;k++){
            fx.indices[indices++]=vertices;fx.indices[indices++]=vertices+k;fx.indices[indices++]=vertices+k+1;
        }
        vertices+=used;
    }
    if(!indices)return 1;
    for(unsigned i=0;i<vertices;i++){
        const gp_render_vertex *v=&fx.vertices[i];
        if(!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->depth)||!isfinite(v->reciprocal_w)||v->reciprocal_w<=0)return 1;
    }
    if(seen.open&&!seen.mine_set){
        seen.mine_set=1;seen.mine[0]=seen.mine[2]=fx.vertices[fx.indices[0]].x;seen.mine[1]=seen.mine[3]=fx.vertices[fx.indices[0]].y;
        for(unsigned i=0;i<indices;i++){
            const gp_render_vertex *v=&fx.vertices[fx.indices[i]];
            if(v->x<seen.mine[0])seen.mine[0]=v->x;
            if(v->x>seen.mine[2])seen.mine[2]=v->x;
            if(v->y<seen.mine[1])seen.mine[1]=v->y;
            if(v->y>seen.mine[3])seen.mine[3]=v->y;
        }
        seen.eye_distance=sqrtf(away[0]*away[0]+away[1]*away[1]+away[2]*away[2]);seen.layer_radius=layer->radius;
    }
    /* Medium: the hot heart of an effect drives the bloom past its ordinary
     * range, which the renderer turns into a wide glare
     * (docs/WEAPON-EFFECTS.md#glare). The bake marks those layers. */
    const float emission=fx.level>1&&(layer->flags&GP_FX_LAYER_GLARE)?GP_RENDER_FX_GLARE_GAIN:layer->bloom;
    const gp_render_material material={.blend=GP_BLEND_ONE_ONE,.depth_test=1,.world_haze=1,.emission_gain=emission};
    static const uint8_t fog[3]={0,0,0};
    if(!gp_render_draw_material(&material,0,fx.vertices,vertices,fx.indices,indices,1.f,fog))return 0;
    fx.stats.triangles+=indices/3;
    return 1;
}

static void rotation(uint32_t seed,float out[9]){
    const float a=unit(seed)*6.2831853f,b=unit(seed+1)*6.2831853f,c=unit(seed+2)*6.2831853f;
    const float ca=cosf(a),sa=sinf(a),cb=cosf(b),sb=sinf(b),cc=cosf(c),sc=sinf(c);
    const float r[9]={cb*cc,cb*sc,-sb, sa*sb*cc-ca*sc,sa*sb*sc+ca*cc,sa*cb, ca*sb*cc+sa*sc,ca*sb*sc-sa*cc,ca*cb};
    memcpy(out,r,sizeof r);
}
static void roll(float angle,float out[9]){
    const float c=cosf(angle),s=sinf(angle);
    const float r[9]={c,s,0,-s,c,0,0,0,1};
    memcpy(out,r,sizeof r);
}
/* The model this one is a part of, as a resource number; 0 when it stands alone. */
static uint32_t parent_of(uint32_t model){
    uint32_t parent=0,slot=0;
    if(!word(model+0x0c,&parent)||!parent||!word(parent+0x28,&slot)||slot<0x50def0)return 0;
    return (slot-0x50def0)/4;
}
/* The glow shapes are also the engine glows of craft; only a missile's is weapon fire. */
static int missile_glow(uint32_t model){
    const uint32_t id=parent_of(model);
    return id==7214||id==7211; /* GpMisIr, GpMisHypr */
}

/* ------------------------------------------------------------ aftermath --
 * Short-lived pieces the module owns (docs/WEAPON-EFFECTS.md#aftermath). An
 * engine effect starts them; after that they move on the game clock alone, so
 * they pause with the game and repeat exactly in a fixed-step run. They are
 * built in world space relative to the eye, as soft triangles in the palettes
 * of the effect that started them, and go to the renderer in a few additive
 * draws at the end of the world pass (a new one when the bloom gain changes). */
typedef struct { float cam[3];uint8_t rgb[3]; } corner;
static const uint8_t (*palette_table(unsigned palette))[3]{
    return fx.gamma_level==10||!fx.gamma_level?gp_fx_palettes[palette]:fx.adjusted[palette];
}
static void colour_at(unsigned palette,float heat,float gain,uint8_t out[3]){
    const uint8_t *c=palette_table(palette)[(unsigned)((heat<0?0:heat>1?1:heat)*255.f+.5f)];
    for(unsigned k=0;k<3;k++){const float value=c[k]*gain;out[k]=(uint8_t)(value<0?0:value>255?255:value+.5f);}
}
static void cross3(const float a[3],const float b[3],float out[3]){
    out[0]=a[1]*b[2]-a[2]*b[1];out[1]=a[2]*b[0]-a[0]*b[2];out[2]=a[0]*b[1]-a[1]*b[0];
}
static float normalise(float v[3]){
    const float length=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
    if(length>1e-9f){v[0]/=length;v[1]/=length;v[2]/=length;}
    return length;
}
static void sphere_point(uint32_t seed,float out[3]){
    const float z=unit(seed)*2.f-1.f,a=unit(seed+1)*6.2831853f,r=sqrtf(1.f-z*z);
    out[0]=r*cosf(a);out[1]=r*sinf(a);out[2]=z;
}
/* World axes as the camera sees them, for points given relative to the eye. */
static void world_placement(const view_state *v,placement *p){
    memset(p,0,sizeof *p);
    memcpy(p->a,v->c,sizeof p->a);
    p->near_z=v->near_z;p->far_z=v->far_z;p->focal_x=v->focal_x;p->focal_y=v->focal_y;
    p->origin_x=v->origin_x;p->origin_y=v->origin_y;p->depth_k=v->depth_k;
}
static void to_camera(const placement *p,const float rel[3],float cam[3]){
    for(unsigned q=0;q<3;q++)cam[q]=rel[0]*p->a[q]+rel[1]*p->a[3+q]+rel[2]*p->a[6+q];
}
static void batch_flush(void){
    if(fx.batch_ni){
        const gp_render_material material={.blend=GP_BLEND_ONE_ONE,.depth_test=1,.world_haze=1,.emission_gain=fx.batch_bloom};
        static const uint8_t fog[3]={0,0,0};
        if(gp_render_draw_material(&material,0,fx.batch_vertices,fx.batch_nv,fx.batch_indices,fx.batch_ni,1.f,fog))
            fx.stats.triangles+=fx.batch_ni/3;
        else if(!fx.batch_failed){fx.batch_failed=1;fprintf(stderr,"[weapon-fx] aftermath: %s\n",gp_render_error());}
    }
    fx.batch_nv=fx.batch_ni=0;
}
/* A convex polygon of three or four corners in camera space: cut at the near
 * plane, with its colours, and added to the batch as a fan. */
static void batch_polygon(const placement *p,const corner *in,unsigned n,float bloom){
    corner out[6];unsigned used=0,lit=0,beyond=0;
    for(unsigned k=0;k<n;k++){lit|=in[k].rgb[0]|in[k].rgb[1]|in[k].rgb[2];beyond+=in[k].cam[2]>p->far_z;}
    if(!lit||beyond==n)return;
    for(unsigned k=0;k<n;k++){
        const corner *a=&in[k],*b=&in[(k+1)%n];
        const int in0=a->cam[2]>=p->near_z,in1=b->cam[2]>=p->near_z;
        if(in0)out[used++]=*a;
        if(in0!=in1){
            const float t=(p->near_z-a->cam[2])/(b->cam[2]-a->cam[2]);
            corner *c=&out[used++];
            for(unsigned q=0;q<3;q++){c->cam[q]=lerp(a->cam[q],b->cam[q],t);c->rgb[q]=(uint8_t)(lerp(a->rgb[q],b->rgb[q],t)+.5f);}
            c->cam[2]=p->near_z;
        }
    }
    if(used<3)return;
    if(bloom!=fx.batch_bloom||fx.batch_nv+used>BATCH_VERTICES||fx.batch_ni+(used-2)*3>BATCH_INDICES){batch_flush();fx.batch_bloom=bloom;}
    const unsigned base=fx.batch_nv;
    for(unsigned k=0;k<used;k++){
        gp_render_vertex *v=&fx.batch_vertices[base+k];
        project(p,out[k].cam,v);
        if(!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->depth)||!isfinite(v->reciprocal_w)||v->reciprocal_w<=0)return;
        v->u=v->v=0;v->rgba[0]=out[k].rgb[0];v->rgba[1]=out[k].rgb[1];v->rgba[2]=out[k].rgb[2];v->rgba[3]=255;
    }
    fx.batch_nv+=used;
    for(unsigned k=1;k+1<used;k++){
        fx.batch_indices[fx.batch_ni++]=base;fx.batch_indices[fx.batch_ni++]=base+k;fx.batch_indices[fx.batch_ni++]=base+k+1;
    }
}
/* A streak that faces the viewer: bright along its middle from a cold tail to
 * a hot head, black at its two side points. */
static void draw_streak(const placement *p,const float head[3],const float dir[3],float length,float width,
                        const uint8_t hot[3],const uint8_t cold[3],float bloom){
    float side[3];cross3(dir,head,side);
    if(normalise(side)<1e-6f)return;
    corner c[4];
    for(unsigned k=0;k<4;k++){
        const float back=k==0?length:k==2?0:length*.3f,across=k==1?width:k==3?-width:0;
        const float at[3]={head[0]-dir[0]*back+side[0]*across,head[1]-dir[1]*back+side[1]*across,head[2]-dir[2]*back+side[2]*across};
        to_camera(p,at,c[k].cam);
        c[k].rgb[0]=c[k].rgb[1]=c[k].rgb[2]=0;
    }
    memcpy(c[0].rgb,cold,3);memcpy(c[2].rgb,hot,3);
    batch_polygon(p,c,4,bloom);
}
/* A soft disc across the direction n: its colour in the middle, black at the rim. */
static void draw_disc(const placement *p,const float centre[3],const float n[3],float radius,const uint8_t rgb[3],unsigned sides,float bloom){
    const float helper[3]={fabsf(n[1])<.9f?0.f:1.f,fabsf(n[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,n,u);
    if(normalise(u)<1e-6f)return;
    cross3(n,u,v);
    corner c[3];to_camera(p,centre,c[0].cam);memcpy(c[0].rgb,rgb,3);
    memset(c[1].rgb,0,3);memset(c[2].rgb,0,3);
    float previous[3]={0,0,0};
    for(unsigned k=0;k<=sides;k++){
        const float a=6.2831853f*(float)(k%sides)/(float)sides,ca=cosf(a)*radius,sa=sinf(a)*radius;
        const float at[3]={centre[0]+u[0]*ca+v[0]*sa,centre[1]+u[1]*ca+v[1]*sa,centre[2]+u[2]*ca+v[2]*sa};
        float cam[3];to_camera(p,at,cam);
        if(k){memcpy(c[1].cam,previous,sizeof previous);memcpy(c[2].cam,cam,sizeof cam);batch_polygon(p,c,3,bloom);}
        memcpy(previous,cam,sizeof cam);
    }
}
/* One length of the missile ribbon between two points: bright along the
 * middle, black at both edges, as wide as each end says. */
static void draw_ribbon(const placement *p,const float a[3],const float b[3],float wa,float wb,const uint8_t ca[3],const uint8_t cb[3]){
    const float along[3]={b[0]-a[0],b[1]-a[1],b[2]-a[2]};
    float side[3];cross3(along,a,side);
    if(normalise(side)<1e-6f)return;
    for(int half=-1;half<=1;half+=2){
        corner c[4];
        const float ea[3]={a[0]+side[0]*wa*half,a[1]+side[1]*wa*half,a[2]+side[2]*wa*half};
        const float eb[3]={b[0]+side[0]*wb*half,b[1]+side[1]*wb*half,b[2]+side[2]*wb*half};
        to_camera(p,ea,c[0].cam);to_camera(p,a,c[1].cam);to_camera(p,b,c[2].cam);to_camera(p,eb,c[3].cam);
        memset(c[0].rgb,0,3);memcpy(c[1].rgb,ca,3);memcpy(c[2].rgb,cb,3);memset(c[3].rgb,0,3);
        batch_polygon(p,c,4,.25f);
    }
    fx.stats.ribbons++;
}
/* Join the glows a missile has dropped, each to the nearest older one that
 * has no newer neighbour yet, and the engine flame to the newest of its line. */
static void ribbon(const placement *p){
    const unsigned n=fx.bead_count;
    if(!n)return;
    uint8_t order[BEADS],newer[BEADS];int16_t older[BEADS];
    for(unsigned i=0;i<n;i++){order[i]=(uint8_t)i;newer[i]=0;older[i]=-1;}
    for(unsigned i=1;i<n;i++){
        const uint8_t moving=order[i];unsigned j=i;
        while(j&&fx.beads[order[j-1]].serial>fx.beads[moving].serial){order[j]=order[j-1];j--;}
        order[j]=moving;
    }
    for(unsigned x=1;x<n;x++){
        const bead *a=&fx.beads[order[x]];float best=RIBBON_REACH*RIBBON_REACH;int found=-1;
        for(unsigned y=0;y<x;y++){
            const unsigned j=order[y];
            if(newer[j]||fx.beads[j].line!=a->line)continue;
            const float d[3]={(float)(a->origin[0]-fx.beads[j].origin[0]),(float)(a->origin[1]-fx.beads[j].origin[1]),(float)(a->origin[2]-fx.beads[j].origin[2])};
            const float d2=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
            if(d2<best){best=d2;found=(int)j;}
        }
        if(found>=0){older[order[x]]=(int16_t)found;newer[found]=1;}
    }
    const int32_t *eye=fx.view.eye;
    for(unsigned i=0;i<n;i++){
        if(older[i]<0)continue;
        const bead *a=&fx.beads[i],*b=&fx.beads[older[i]];
        const float ra[3]={(float)(a->origin[0]-eye[0]),(float)(a->origin[1]-eye[1]),(float)(a->origin[2]-eye[2])};
        const float rb[3]={(float)(b->origin[0]-eye[0]),(float)(b->origin[1]-eye[1]),(float)(b->origin[2]-eye[2])};
        uint8_t ca[3],cb[3];
        colour_at(a->palette,.36f+.28f*a->heat,.62f,ca);colour_at(b->palette,.36f+.28f*b->heat,.62f,cb);
        draw_ribbon(p,ra,rb,a->size*.2f,b->size*.2f,ca,cb);
    }
    for(unsigned f=0;f<fx.flame_count;f++){
        const bead *a=&fx.flames[f];float best=RIBBON_REACH*RIBBON_REACH;int found=-1;
        for(unsigned j=0;j<n;j++){
            if(newer[j]||fx.beads[j].line!=a->line)continue;
            const float d[3]={(float)(a->origin[0]-fx.beads[j].origin[0]),(float)(a->origin[1]-fx.beads[j].origin[1]),(float)(a->origin[2]-fx.beads[j].origin[2])};
            const float d2=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
            if(d2<best){best=d2;found=(int)j;}
        }
        if(found<0)continue;
        newer[found]=1;
        const bead *b=&fx.beads[found];
        const float ra[3]={(float)(a->origin[0]-eye[0]),(float)(a->origin[1]-eye[1]),(float)(a->origin[2]-eye[2])};
        const float rb[3]={(float)(b->origin[0]-eye[0]),(float)(b->origin[1]-eye[1]),(float)(b->origin[2]-eye[2])};
        uint8_t ca[3],cb[3];
        colour_at(a->palette,.8f,.8f,ca);colour_at(b->palette,.36f+.28f*b->heat,.62f,cb);
        draw_ribbon(p,ra,rb,a->size*.22f,b->size*.2f,ca,cb);
    }
}
static particle *particle_new(void){
    for(unsigned n=0;n<PARTICLES;n++){
        particle *q=&fx.particles[fx.particle_next];fx.particle_next=(fx.particle_next+1)%PARTICLES;
        if(!q->kind){memset(q,0,sizeof *q);fx.live++;fx.stats.particles++;return q;}
    }
    return NULL;
}
/* The engine draws several shapes for one hit. One aftermath per place and moment. */
static int event_new(unsigned kind,const int32_t origin[3],float reach,uint32_t tick,uint32_t window){
    for(unsigned i=0;i<EVENTS;i++){
        const event *e=&fx.events[i];
        if(e->kind!=kind+1||tick-e->tick>window)continue;
        const float d[3]={(float)(origin[0]-e->origin[0]),(float)(origin[1]-e->origin[1]),(float)(origin[2]-e->origin[2])};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<reach*reach)return 0;
    }
    event *e=&fx.events[fx.event_next++%EVENTS];
    e->kind=(uint8_t)(kind+1);e->tick=tick;memcpy(e->origin,origin,sizeof e->origin);
    return 1;
}
static void particle_at(particle *q,const int32_t origin[3],const float offset[3]){
    for(unsigned k=0;k<3;k++)q->pos[k]=(double)origin[k]+(offset?offset[k]:0);
}
/* A cannon hit: sparks thrown off the surface and a spot left glowing on it. */
static void spawn_impact(const int32_t origin[3],const float normal[3],float size,unsigned palette,uint32_t seed,uint32_t tick){
    const float helper[3]={fabsf(normal[1])<.9f?0.f:1.f,fabsf(normal[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,normal,u);
    if(normalise(u)<1e-6f)return;
    cross3(normal,u,v);
    const float lift[3]={normal[0]*size*.03f,normal[1]*size*.03f,normal[2]*size*.03f};
    for(unsigned k=0;k<9;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+k*31u;
        const float tilt=.35f+1.05f*unit(r),turn=6.2831853f*unit(r+1),speed=size*(.004f+.007f*unit(r+2));
        const float st=sinf(tilt),ct=cosf(tilt),cu=cosf(turn)*st,sv=sinf(turn)*st;
        for(unsigned i=0;i<3;i++)q->vel[i]=(normal[i]*ct+u[i]*cu+v[i]*sv)*speed;
        particle_at(q,origin,lift);
        q->kind=P_SPARK;q->palette=(uint8_t)palette;q->heat=1.f;q->size=size*.028f;q->gravity=size*1.6e-5f;q->drag=600.f;
        q->life=(uint16_t)(260+220*unit(r+3));q->born=tick;q->seed=r;
    }
    particle *q=particle_new();if(!q)return;
    particle_at(q,origin,NULL);memcpy(q->normal,normal,sizeof q->normal);
    q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=.55f;q->size=size*.15f;q->life=900;q->born=tick;q->seed=seed;
}
/* A rocket's impact flash: fast sparks in every direction. */
static void spawn_burst(const int32_t origin[3],float size,uint32_t seed,uint32_t tick){
    for(unsigned k=0;k<14;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+k*37u;
        float dir[3];sphere_point(r,dir);
        const float speed=size*(.0015f+.0028f*unit(r+2));
        for(unsigned i=0;i<3;i++)q->vel[i]=dir[i]*speed;
        particle_at(q,origin,NULL);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_FLASH;q->heat=.92f;q->size=size*.008f;q->gravity=size*4e-6f;q->drag=500.f;
        q->life=(uint16_t)(300+300*unit(r+3));q->born=tick;q->seed=r;
    }
}
/* An explosion: embers that fly out, arc and fall, and a glow where it was. */
static void spawn_explosion(const int32_t origin[3],float size,uint32_t seed,uint32_t tick){
    for(unsigned k=0;k<12;k++){
        particle *q=particle_new();if(!q)return;
        const uint32_t r=seed+k*41u;
        float dir[3];sphere_point(r,dir);
        dir[1]-=GRAVITY_Y*.35f;normalise(dir); /* thrown upward a little more than down */
        const float speed=size*(.0012f+.002f*unit(r+2));
        const float start[3]={dir[0]*size*.3f,dir[1]*size*.3f,dir[2]*size*.3f};
        for(unsigned i=0;i<3;i++)q->vel[i]=dir[i]*speed;
        particle_at(q,origin,start);
        q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.78f+.22f*unit(r+4);q->size=size*.014f;q->gravity=size*2.2e-6f;q->drag=900.f;
        q->life=(uint16_t)(700+800*unit(r+3));q->born=tick;q->seed=r;
    }
    particle *q=particle_new();if(!q)return;
    particle_at(q,origin,NULL);
    q->kind=P_AFTERGLOW;q->palette=GP_FX_PALETTE_FIRE;q->heat=.3f;q->size=size*1.15f;q->life=1900;q->born=tick;q->seed=seed;
}
/* Move what is alive by the game clock and draw it. */
static void aftermath(void){
    uint32_t tick=0;
    if(!word(0x509e90,&tick))return;
    const uint32_t elapsed=tick<fx.aftermath_tick?0:tick-fx.aftermath_tick;
    fx.aftermath_tick=tick;
    if(!fx.live&&!fx.mote_count&&!(fx.bead_count>1||(fx.bead_count&&fx.flame_count)))return;
    const int visible=fx.view.ok||view_read(&fx.view);
    placement p;
    if(visible)world_placement(&fx.view,&p);
    const float dt=elapsed>100?100.f:(float)elapsed;
    fx.batch_nv=fx.batch_ni=0;fx.batch_bloom=1.f;
    unsigned live=0;
    for(unsigned i=0;i<PARTICLES;i++){
        particle *q=&fx.particles[i];
        if(!q->kind)continue;
        const uint32_t age_ms=tick-q->born;
        if(age_ms>=q->life){q->kind=P_FREE;continue;}
        live++;
        const int moving=q->kind==P_SPARK||q->kind==P_EMBER;
        if(moving&&dt>0){
            const float keep=dt<q->drag?1.f-dt/q->drag:0.f;
            q->vel[1]+=GRAVITY_Y*q->gravity*dt;
            for(unsigned k=0;k<3;k++){q->vel[k]*=keep;q->pos[k]+=(double)(q->vel[k]*dt);}
        }
        if(!visible)continue;
        const float age=(float)age_ms/(float)q->life;
        const float rel[3]={(float)(q->pos[0]-fx.view.eye[0]),(float)(q->pos[1]-fx.view.eye[1]),(float)(q->pos[2]-fx.view.eye[2])};
        uint8_t hot[3],cold[3];
        if(moving){
            float dir[3]={q->vel[0],q->vel[1],q->vel[2]};
            const float speed=normalise(dir);
            if(speed<1e-6f)continue;
            float heat=q->heat,stretch=28.f;
            if(q->kind==P_SPARK)heat*=powf(1.f-age,1.2f);
            else{
                heat*=powf(1.f-age,.9f)*(.78f+.22f*sinf((float)(tick%4096)*.021f+unit(q->seed)*6.2831853f));
                stretch=42.f;
            }
            const float floor_length=q->size*3.f,length=speed*stretch>floor_length?speed*stretch:floor_length;
            colour_at(q->palette,heat,1.f,hot);colour_at(q->palette,heat*.3f,1.f,cold);
            draw_streak(&p,rel,dir,length,q->size*(1.f-.4f*age),hot,cold,1.f);
        }else if(q->kind==P_HOTSPOT){
            /* Seen only from in front of the surface, and lifted off it by more
             * than the depth buffer can confuse at that distance. */
            const float facing=-(q->normal[0]*rel[0]+q->normal[1]*rel[1]+q->normal[2]*rel[2]);
            if(!(facing>0))continue;
            const float distance=sqrtf(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),lift=16.f+distance*.0005f;
            const float centre[3]={rel[0]+q->normal[0]*lift,rel[1]+q->normal[1]*lift,rel[2]+q->normal[2]*lift};
            colour_at(q->palette,q->heat*powf(1.f-age,1.5f),.9f,hot);
            draw_disc(&p,centre,q->normal,q->size*(1.f-.25f*age),hot,10,.25f);
        }else{
            float toward[3]={-rel[0],-rel[1],-rel[2]};
            if(normalise(toward)<1e-6f)continue;
            colour_at(q->palette,q->heat*sinf(3.14159265f*age),1.f,hot);
            draw_disc(&p,rel,toward,q->size*(.85f+.35f*age),hot,14,.25f);
        }
    }
    fx.live=live;
    if(visible){
        /* A tail behind each bit the engine is throwing, as long as it is fast. */
        for(unsigned i=0;i<fx.mote_count;i++){
            const mote *m=&fx.motes[i];
            float dir[3]={m->vel[0],m->vel[1],m->vel[2]};
            const float speed=normalise(dir);
            if(speed<.5f)continue;
            const float rel[3]={(float)(m->origin[0]-fx.view.eye[0]),(float)(m->origin[1]-fx.view.eye[1]),(float)(m->origin[2]-fx.view.eye[2])};
            float length=speed*90.f;
            if(length>m->size*8.f)length=m->size*8.f;
            uint8_t hot[3],cold[3];
            colour_at(m->palette,.5f+.3f*m->heat,.8f,hot);colour_at(m->palette,.2f,.8f,cold);
            draw_streak(&p,rel,dir,length,m->size*.4f,hot,cold,1.f);
            fx.stats.ribbons++;
        }
        ribbon(&p);
    }
    batch_flush();
}
/* ---------------------------------------------------------------- lights --
 * Medium: what each effect casts on the world around it. Collected while the
 * world is drawn, in the effect's camera space, and handed to the renderer
 * after the opaque world is complete (docs/WEAPON-EFFECTS.md#cast-light). */
static void light_add(const placement *p,float mesh_z,float radius,unsigned palette,float heat,float intensity){
    if(fx.level<2||!(intensity>.02f)||!(radius>1.f))return;
    light l;
    for(unsigned q=0;q<3;q++)l.cam[q]=p->t[q]+mesh_z*p->a[6+q];
    if(l.cam[2]+radius<p->near_z||l.cam[2]-radius>p->far_z)return;
    uint8_t rgb[3];colour_at(palette,heat,1.f,rgb);
    for(unsigned q=0;q<3;q++)l.rgb[q]=rgb[q]/255.f*intensity;
    l.radius=radius;
    /* Several shapes of one hit stand in the same place: one light for them. */
    for(unsigned i=0;i<fx.light_count;i++){
        light *o=&fx.lights[i];
        const float d[3]={l.cam[0]-o->cam[0],l.cam[1]-o->cam[1],l.cam[2]-o->cam[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]>radius*radius*.09f||o->radius>radius*2.f||radius>o->radius*2.f)continue;
        for(unsigned q=0;q<3;q++){const float both=o->rgb[q]>l.rgb[q]?o->rgb[q]+l.rgb[q]*.3f:l.rgb[q]+o->rgb[q]*.3f;o->rgb[q]=both;}
        if(radius>o->radius)o->radius=radius;
        return;
    }
    if(fx.light_count<LIGHTS)fx.lights[fx.light_count++]=l;
}
void gp_weapon_fx_lights_apply(void){
    const unsigned count=fx.light_count;
    fx.light_count=0;
    if(fx.level<2||!count||!fx.view.ok||!gp_render_fx_lights_available())return;
    /* The strongest on screen first: brightness times the square of the
     * radius as the camera sees it. */
    for(unsigned i=0;i<count;i++){
        light *l=&fx.lights[i];
        const float depth=l->cam[2]>l->radius*.25f?l->cam[2]:l->radius*.25f,seen=l->radius/depth;
        l->score=(l->rgb[0]+l->rgb[1]+l->rgb[2])*seen*seen;
    }
    gp_render_fx_light chosen[GP_RENDER_FX_LIGHTS];unsigned used=0;
    while(used<GP_RENDER_FX_LIGHTS){
        int best=-1;
        for(unsigned i=0;i<count;i++)if(fx.lights[i].score>0&&(best<0||fx.lights[i].score>fx.lights[best].score))best=(int)i;
        if(best<0)break;
        const light *l=&fx.lights[best];
        gp_render_fx_light *out=&chosen[used++];
        memcpy(out->position,l->cam,sizeof out->position);out->radius=l->radius;memcpy(out->rgb,l->rgb,sizeof out->rgb);
        fx.lights[best].score=0;
    }
    if(!used)return;
    gp_render_fx_view view={.origin_x=fx.view.origin_x,.origin_y=fx.view.origin_y,.focal_x=fx.view.focal_x,.focal_y=fx.view.focal_y,
                            .near_z=fx.view.near_z,.far_z=fx.view.far_z};
    /* The camera matrix carries the field of view: its columns are not unit
     * length. The renderer measures a light's reach in world units. */
    for(unsigned i=0;i<3;i++){
        const float *c=fx.view.c;
        const float length=sqrtf(c[i]*c[i]+c[3+i]*c[3+i]+c[6+i]*c[6+i]);
        view.axis[i]=length>1e-6f?1.f/length:1.f;
    }
    static int failed;
    if(gp_render_fx_lights(&view,chosen,used))fx.stats.lights+=used;
    else if(!failed){failed=1;fprintf(stderr,"[weapon-fx] cast light: %s\n",gp_render_error());}
}

static int replace(uint32_t record,const gp_weapon_fx_source *source){
    uint32_t tick=0,transform=0,model=0;uint16_t scale=0;int32_t origin[3];int16_t basis[9];
    if(!word(0x509e90,&tick)||!word(record+0x18,&transform)||!transform||!word(record+0x1c,&model)||
       !read_bytes(transform,basis,sizeof basis)||!read_bytes(transform+0x16,origin,sizeof origin)||
       !read_bytes(transform+0x4a,&scale,2)||!scale)return 0;
    int asset_id,snap=0,from=-1,to=-1;float progress=0,spin[9]={1,0,0,0,1,0,0,0,1};
    instance *it=NULL;int trail=0,thrown=0;
    unsigned skip=0;  /* layers of the asset left out, one bit each */
    float size=1.f;   /* the asset's size against the shape it stands for */
    switch(source->kind){
    case GP_FX_TRACER:{
        asset_id=GP_FX_ASSET_TRACER;from=GP_FX_PALETTE_TRACER_ORANGE;to=GP_FX_PALETTE_TRACER_ORANGE+source->variant;
        progress=fmodf((float)(tick%4096)/380.f+unit(model),1.f);
        roll(unit(model+7)*6.2831853f,spin);
    }break;
    case GP_FX_MUZZLE:{
        const uint32_t shot=hash(tick*2654435761u^model);
        asset_id=GP_FX_ASSET_MUZZLE;snap=1;
        progress=(float)(shot%gp_fx_assets[0][asset_id].frames)/(float)gp_fx_assets[0][asset_id].frames;
        roll(unit(shot)*6.2831853f,spin);
    }break;
    case GP_FX_SPIKE:{
        it=track(model,source,tick,scale,0);
        asset_id=GP_FX_ASSET_SPIKE;from=GP_FX_PALETTE_SPARK_PINK;to=source->variant?GP_FX_PALETTE_SPARK_PINK:GP_FX_PALETTE_SPARK_GOLD;
        progress=1.f-(float)scale/(float)it->first_scale;
        roll(unit(it->seed)*6.2831853f,spin);
    }break;
    case GP_FX_IMPACT_HAZE:asset_id=GP_FX_ASSET_IMPACT_HAZE;break;
    case GP_FX_EXHAUST_HAZE:{
        it=track(model,source,tick,scale,0);
        asset_id=GP_FX_ASSET_LAUNCH_PUFF;progress=1.f-(float)scale/(float)it->first_scale;
        rotation(it->seed,spin);
        /* The same haze, several times the size, is part of a Firestreak's
         * explosion: there it has no ignition of its own. */
        if(it->first_scale>EXPLOSION_HAZE_SCALE)skip=1u<<2;
    }break;
    case GP_FX_MISSILE_GLOW:{
        /* One mesh for every missile, in the colours of its own glow texture:
         * 0 the IR missile's, 1 the hypervelocity missile's, 2 the Firestreak's
         * and Starburst's. */
        static const uint8_t colours[]={GP_FX_PALETTE_GLOW,GP_FX_PALETTE_GLOW_GREEN,GP_FX_PALETTE_GLOW_BLUE};
        if(source->variant>=sizeof colours)return 0;
        from=GP_FX_PALETTE_GLOW;to=colours[source->variant];
        if(fx.depth==1){
            /* Standing alone: the trail a missile leaves, shrinking where it was dropped. */
            it=track(model,source,tick,scale,0);trail=1;
            asset_id=GP_FX_ASSET_TRAIL_GLOW;progress=1.f-(float)scale/(float)it->first_scale;
            rotation(it->seed,spin);
        }else if(missile_glow(model)){
            asset_id=GP_FX_ASSET_MISSILE_FLAME;progress=fmodf((float)(tick%4096)/260.f+unit(model),1.f);
        }else return 0; /* a craft's engine glow: not weapon fire */
    }break;
    case GP_FX_BOLT:{
        asset_id=GP_FX_ASSET_BOLT;from=GP_FX_PALETTE_GLOW_GREEN;to=source->variant?GP_FX_PALETTE_GLOW_BLUE:GP_FX_PALETTE_GLOW_GREEN;
        if(fx.depth==1){
            /* A length of the hypervelocity missile's wake. The engine launches
             * each at full size and shrinks it away as it flies. */
            it=track(model,source,tick,scale,0);
            progress=1.f-(float)scale/(float)it->first_scale;
            roll(unit(it->seed)*6.2831853f,spin);
        }else{
            /* Carried by a Starburst's submunition at one size: the shimmer
             * runs back and forth on the game clock. */
            const float phase=fmodf((float)(tick%4096)/600.f+unit(model),1.f);
            progress=.25f+.6f*(phase<.5f?phase*2.f:2.f-phase*2.f);
            roll(unit(model)*6.2831853f,spin);
        }
    }break;
    case GP_FX_GLOW:{
        /* Standing alone: the glows a Firestreak drops along its path
         * (white-violet, large) and the bits its explosion throws (both
         * colours, small). As a part of something else it is not weapon fire. */
        if(fx.depth!=1)return 0;
        it=track(model,source,tick,scale,0);
        asset_id=GP_FX_ASSET_MOTE;skip=1u<<1;
        from=GP_FX_PALETTE_GLOW_VIOLET;to=source->variant?GP_FX_PALETTE_GLOW_AMBER:GP_FX_PALETTE_GLOW_VIOLET;
        progress=1.f-(float)scale/(float)it->first_scale;
        rotation(it->seed,spin);
        if(!source->variant&&it->first_scale>=TRAIL_GLOW_SCALE)trail=1;else thrown=1;
    }break;
    case GP_FX_PARTICLE:{
        /* The star-shaped bits of the same explosion. Upright, as the sprite is. */
        if(fx.depth!=1)return 0;
        it=track(model,source,tick,scale,0);
        asset_id=GP_FX_ASSET_MOTE;skip=1u<<0;to=GP_FX_PALETTE_MOTE;
        progress=1.f-(float)scale/(float)it->first_scale;
        thrown=1;
    }break;
    case GP_FX_BURST_HAZE:
        /* A Starburst submunition's hit: the impact dome in the haze's own blue-grey. */
        asset_id=GP_FX_ASSET_IMPACT_HAZE;from=GP_FX_PALETTE_HAZE;to=GP_FX_PALETTE_HAZE_BLUE;size=BURST_HAZE_SIZE;
        break;
    case GP_FX_FLASH:{
        it=track(model,source,tick,scale,0);
        asset_id=GP_FX_ASSET_FLASH;progress=1.f-(float)scale/(float)it->first_scale;
        rotation(it->seed,spin);
    }break;
    case GP_FX_FIREBALL:{
        it=track(model,source,tick,scale,32);
        asset_id=source->variant==4||source->variant==6?GP_FX_ASSET_FIRECLOUD:GP_FX_ASSET_FIREBALL;
        float part=(float)(tick-it->frame_tick)/it->frame_ms;if(part>1)part=1;
        progress=((float)source->frame+part)/(float)source->frames;
        rotation(it->seed+source->variant*977u,spin);
    }break;
    case GP_FX_SHOCK:{
        it=track(model,source,tick,scale,110);
        asset_id=GP_FX_ASSET_SHOCK;
        float part=(float)(tick-it->frame_tick)/it->frame_ms;if(part>1)part=1;
        progress=((float)source->frame+part)/(float)source->frames;
    }break;
    default:return 0;
    }
    if(progress<0)progress=0;
    if(progress>1)progress=1;
    const gp_fx_asset *asset=&gp_fx_assets[0][asset_id];
    /* local = spin . basis: mesh axes in world coordinates. */
    float local[9];
    for(unsigned k=0;k<3;k++)for(unsigned j=0;j<3;j++){
        float sum=0;
        for(unsigned m=0;m<3;m++)sum+=spin[k*3+m]*(basis[m*3+j]/16384.f);
        local[k*3+j]=sum;
    }
    placement p;
    if(!camera(&p,origin,local,scale/256.f*size))return 0;
    float level=1.f;
    if(source->kind==GP_FX_SHOCK){
        /* The original ring is flat: from its own plane it is a thin, faint
         * line. The mesh has depth and three layers, which would pile up there
         * into a bright bar, so below SHOCK_GRAZE of facing it is flattened and
         * dimmed towards that line. Seen from above or below it is unchanged. */
        const float away=sqrtf(p.eye[0]*p.eye[0]+p.eye[1]*p.eye[1]+p.eye[2]*p.eye[2]);
        float facing=away>1e-3f?fabsf(p.eye[2])/away/SHOCK_GRAZE:1.f;
        if(facing<1.f){
            const float flat=SHOCK_EDGE_DEPTH+(1.f-SHOCK_EDGE_DEPTH)*facing;
            for(unsigned q=6;q<9;q++)p.a[q]*=flat;
            level=SHOCK_EDGE_LEVEL+(1.f-SHOCK_EDGE_LEVEL)*facing;
        }
    }
    fx.stats.effects++;fx.stats.kinds[source->kind]++;
    /* What this effect starts or feeds beyond its own mesh: the aftermath,
     * the missile ribbon and, at medium, a light on the world. Sizes are in
     * world units: mesh units times the engine's scale. */
    {
        const int fresh=it&&it->fresh;
        if(it)it->fresh=0;
        const float unit_size=(float)scale/256.f,first_size=it?(float)it->first_scale/256.f:unit_size;
        const float fade=1.f-progress;
        switch(source->kind){
        /* Lights (medium). The engine lights the surroundings of a rocket or
         * missile launch itself, in every level including original, so the
         * launch puff and the missile's flame add none of their own. */
        case GP_FX_TRACER:light_add(&p,9308.f,3600.f*unit_size,(unsigned)to,.62f,.3f);break;
        case GP_FX_MUZZLE:light_add(&p,150.f,4200.f*unit_size,GP_FX_PALETTE_MUZZLE,.62f,.9f);break;
        case GP_FX_SPIKE:
            if(fresh&&event_new(source->kind,origin,1200.f*first_size,tick,120))
                spawn_impact(origin,&local[6],3600.f*first_size,(unsigned)to,it->seed,tick);
            /* Off the surface, so the wall around the hit faces the light. */
            light_add(&p,1400.f,6500.f*first_size,(unsigned)to,.85f,.9f*fade);
            break;
        case GP_FX_MISSILE_GLOW:
            if(trail){
                if(fx.bead_count<BEADS)fx.beads[fx.bead_count++]=(bead){{origin[0],origin[1],origin[2]},SPRITE_HALF*unit_size,fade,it->serial,(uint8_t)to,source->variant};
            }else if(fx.flame_count<FLAMES)fx.flames[fx.flame_count++]=(bead){{origin[0],origin[1],origin[2]},SPRITE_HALF*unit_size,1.f,0,(uint8_t)to,source->variant};
            break;
        case GP_FX_GLOW:case GP_FX_PARTICLE:
            if(trail){
                /* A Firestreak's trail: joined to the blue flame of its missile (glow variant 2). */
                if(fx.bead_count<BEADS)fx.beads[fx.bead_count++]=(bead){{origin[0],origin[1],origin[2]},SPRITE_HALF*unit_size,fade,it->serial,(uint8_t)to,2};
            }else if(thrown){
                drift(it,origin,tick);
                if(fx.mote_count<MOTES)fx.motes[fx.mote_count++]=(mote){{origin[0],origin[1],origin[2]},{it->vel[0],it->vel[1],it->vel[2]},SPRITE_HALF*unit_size,fade,(uint8_t)to};
            }
            break;
        /* GP_FX_BOLT adds no light: the engine tints the surroundings of a
         * hypervelocity missile green itself, at every level. */
        case GP_FX_FLASH:
            if(fresh&&event_new(source->kind,origin,SPRITE_HALF*.5f*first_size,tick,300))
                spawn_burst(origin,SPRITE_HALF*first_size,it->seed,tick);
            light_add(&p,0,SPRITE_HALF*2.f*first_size,GP_FX_PALETTE_FLASH,.78f,1.6f*powf(fade,1.5f));
            break;
        case GP_FX_FIREBALL:{
            const float grown=unit_size<first_size*2.f?unit_size:first_size*2.f;
            if(fresh&&event_new(source->kind,origin,SPRITE_HALF*first_size,tick,400))
                spawn_explosion(origin,SPRITE_HALF*first_size*1.25f,it->seed,tick);
            light_add(&p,0,SPRITE_HALF*3.f*grown,GP_FX_PALETTE_FIRE,.78f-.4f*progress,1.5f*powf(fade,1.3f));
        }break;
        default:break;
        }
    }
    /* Pixels per mesh unit across the screen at the effect's centre. The
     * engine's camera matrix carries the field of view, so its columns are
     * not unit length. Zero when the centre is not in front of the near plane. */
    const float unit_px=p.t[2]>p.near_z?p.focal_x*.5f/p.t[2]*sqrtf(p.a[0]*p.a[0]+p.a[3]*p.a[3]+p.a[6]*p.a[6]):0;
    if(fx.trace>2&&unit_px>0){
        memset(&seen,0,sizeof seen);seen.open=1;seen.kind=source->kind;seen.scale=scale;
        seen.centre[0]=p.origin_x+p.focal_x*p.t[0]/p.t[2]*.5f;seen.centre[1]=p.origin_y-p.focal_y*p.t[1]/p.t[2]*.5f;
        seen.unit_px=unit_px;
    }
    /* Whole effect behind the camera, beyond the far plane or off the screen. */
    const float reach=asset->radius*scale/256.f*size;
    if(p.t[2]+reach<p.near_z||p.t[2]-reach>p.far_z)return 1;
    if(p.t[2]>reach){
        const float z=p.t[2]-reach;
        if(fabsf(p.t[0])-reach>z*2.f*(p.origin_x+1)/p.focal_x*1.5f||fabsf(p.t[1])-reach>z*2.f*(p.origin_y+1)/p.focal_y*1.5f)return 1;
    }
    const uint64_t before=fx.stats.triangles;
    for(unsigned i=0;i<asset->layers;i++){
        /* The detail for this layer: by its own radius in pixels, so a small
         * round part of a long mesh is still judged by its own size. Near the
         * camera plane the size is not meaningful and the finest is used. */
        int detail=0;
        if(fx.detail>=0)detail=fx.detail;
        else if(unit_px>0&&p.t[2]>reach+p.near_z){
            const float pixels=asset->layer[i].radius*unit_px;
            detail=pixels>=NEAR_PIXELS?0:pixels>=MIDDLE_PIXELS?1:2;
        }
        if(skip>>i&1)continue;
        const gp_fx_layer *layer=&gp_fx_assets[detail][asset_id].layer[i];
        fx.detail_layers[detail]++;
        if(!emit(asset,layer,&p,progress,snap,layer->palette==from?to:layer->palette,level)){
            fprintf(stderr,"[weapon-fx] %s: %s\n",asset->name,gp_render_error());
            /* Nothing of it is in the frame: the original draws instead. If
             * part is, do not draw the original over it. */
            return fx.stats.triangles>before;
        }
    }
    return 1;
}

void gp_weapon_fx_shape_begin(uint32_t record){
    fx.depth++;
    if(!record||!fx.world_open||fx.suppressing||(!fx.enabled&&fx.trace<2))return;
    const gp_weapon_fx_source *source=identify(record);
    if(!source){if(fx.trace>3)trace_unknown(record);return;}
    if(fx.trace>1)trace_source(record,source);
    if(!fx.enabled)return;
    struct timespec t0={0},t1={0};
    if(fx.trace)clock_gettime(CLOCK_MONOTONIC,&t0);
    const int replaced=replace(record,source);
    if(fx.trace){
        clock_gettime(CLOCK_MONOTONIC,&t1);
        fx.traced_ns+=(uint64_t)((int64_t)(t1.tv_sec-t0.tv_sec)*1000000000+(t1.tv_nsec-t0.tv_nsec));
    }
    if(!replaced)return;
    /* The replacement is in the frame: hold the original shape's packets back. */
    gp_render_suppress_draws(1);fx.suppressing=1;fx.suppress_depth=fx.depth;
}
void gp_weapon_fx_shape_end(void){
    if(fx.suppressing&&fx.depth==fx.suppress_depth)release();
    if(fx.depth)fx.depth--;
}
