/* Remastered weapon fire (docs/WEAPON-EFFECTS.md): the generated tables, and
 * the rules for when an original shape is replaced and when it is left to
 * draw as the game drew it. The renderer, the engine view and guest memory
 * are stood in for here, so no game data is needed. */
#include "weapon_fx.h"
#include "weapon_fx_assets.h"
#include "weapon_fx_catalog.h"
#include "engine_geometry.h"
#include "native_render.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t guest[0x600000];
int hle_vm_read_owned(uint32_t address,void *out,size_t size){
    if(address>sizeof guest||size>sizeof guest-address)return 0;
    memcpy(out,guest+address,size);return 1;
}
static void put32(uint32_t a,uint32_t v){memcpy(guest+a,&v,4);}
static void put16(uint32_t a,int v){int16_t w=(int16_t)v;memcpy(guest+a,&w,2);}

/* What the stand-in renderer was given. */
typedef struct {
    int held,draws,fail;size_t triangles,unused;
    float box[4],brightest[2],emission;unsigned peak;unsigned long long light,rgb[3];
    gp_render_material material;
} seen_state;
/* seen: the replacement meshes of the frame. after: what the aftermath drew
 * when the world pass ended (finish). */
static seen_state seen,after;
static void clear(void){int held=seen.held,fail=seen.fail;memset(&seen,0,sizeof seen);seen.held=held;seen.fail=fail;seen.box[0]=seen.box[1]=1e9f;seen.box[2]=seen.box[3]=-1e9f;}
void gp_render_suppress_draws(int enabled){seen.held=enabled;}
void gp_render_observe_suppressed(gp_render_suppressed_observer observer){(void)observer;}
const char *gp_render_error(void){return "stand-in renderer failure";}
int gp_render_draw_material(const gp_render_material *material,uint32_t texture,const gp_render_vertex *v,size_t n,
                            const uint32_t *indices,size_t count,float visibility,const uint8_t fog[3]){
    (void)fog;
    if(seen.fail)return 0;
    assert(!seen.held);                 /* a replacement is never drawn while packets are held back */
    assert(!texture&&visibility==1.f&&count&&count%3==0);
    seen.material=*material;seen.draws++;seen.triangles+=count/3;
    if(material->emission_gain>seen.emission)seen.emission=material->emission_gain;
    static uint8_t used[GP_WEAPON_FX_MAX_VERTICES+GP_WEAPON_FX_MAX_INDICES];
    assert(n<=sizeof used);memset(used,0,n);
    for(size_t i=0;i<count;i++)if(indices[i]<n)used[indices[i]]=1;
    for(size_t i=0;i<n;i++)seen.unused+=!used[i];
    for(size_t i=0;i<count;i++){
        assert(indices[i]<n);
        const gp_render_vertex *p=&v[indices[i]];
        assert(isfinite(p->x)&&isfinite(p->y)&&p->depth>=0&&p->depth<=1&&p->reciprocal_w>0&&p->rgba[3]==255);
        const unsigned level=(unsigned)p->rgba[0]+p->rgba[1]+p->rgba[2];
        seen.light+=level;
        for(unsigned k=0;k<3;k++)seen.rgb[k]+=p->rgba[k];
        if(level>seen.peak){seen.peak=level;seen.brightest[0]=p->x;seen.brightest[1]=p->y;}
        /* The box is of every corner drawn: a glow's outline is black. */
        if(p->x<seen.box[0])seen.box[0]=p->x;
        if(p->y<seen.box[1])seen.box[1]=p->y;
        if(p->x>seen.box[2])seen.box[2]=p->x;
        if(p->y>seen.box[3])seen.box[3]=p->y;
    }
    return 1;
}
/* The medium level's renderer half: what it was switched to and handed. */
static struct {
    int glare,enabled,calls;unsigned count;
    gp_render_fx_light lights[GP_RENDER_FX_LIGHTS];gp_render_fx_view view;
} cast;
void gp_render_fx_glare_enable(int enabled){cast.glare=enabled;}
void gp_render_fx_lights_enable(int enabled){cast.enabled=enabled;}
int gp_render_fx_lights_available(void){return cast.enabled;}
int gp_render_fx_lights(const gp_render_fx_view *view,const gp_render_fx_light *lights,unsigned count){
    assert(view&&lights&&count&&count<=GP_RENDER_FX_LIGHTS);
    cast.calls++;cast.count=count;cast.view=*view;memcpy(cast.lights,lights,count*sizeof *lights);
    return 1;
}
static gp_render_phase phase=GP_RENDER_GAME;
int gp_native_engine_active(void){return 1;}
int gp_native_engine_phase(gp_render_phase *out){*out=phase;return 1;}
int gp_native_engine_view(gp_engine_view *out){memset(out,0,sizeof *out);out->near_depth=16;out->far_depth=65536;return 1;}

/* A scene: the camera at the origin looking along +Z with the engine's
 * field-of-view factor in its matrix, and one shape record per kind. */
enum { EYE=0x100000, RECORD=0x200000, PAYLOAD=0x210000, TRANSFORM=0x220000, MODEL=0x230000, PARENT=0x240000, STEP=0x1000,
       DISTANCE=40000, FOCAL=1280 };
static const float fov=.5625f;
static const gp_weapon_fx_source *source_of(int kind,int variant){
    for(size_t i=0;i<sizeof gp_weapon_fx_sources/sizeof *gp_weapon_fx_sources;i++)
        if(gp_weapon_fx_sources[i].kind==kind&&gp_weapon_fx_sources[i].variant==variant&&!gp_weapon_fx_sources[i].frame)return &gp_weapon_fx_sources[i];
    assert(!"kind is in the catalogue");return NULL;
}
static uint32_t record(int slot,int kind,int variant,int scale,int z){
    const gp_weapon_fx_source *source=source_of(kind,variant);
    const uint32_t r=RECORD+slot*STEP,payload=PAYLOAD+slot*STEP,transform=TRANSFORM+slot*STEP,model=MODEL+slot*STEP;
    put32(r+0x14,payload);put32(payload-24,source->size);put32(payload-20,0);put32(payload-12,source->location);
    put32(r+0x18,transform);put32(r+0x1c,model);
    memset(guest+transform,0,0x4c);
    put16(transform,16384);put16(transform+8,16384);put16(transform+16,16384);
    put32(transform+0x16+8,(uint32_t)z);put16(transform+0x4a,scale);
    put32(model+0x0c,0);
    return r;
}
static void scene(void){
    memset(guest,0,sizeof guest);
    put32(0x509e90,1000);put32(0x541d60,EYE);
    put16(0x53dea4,(int)(16384*fov));put16(0x53dea4+8,(int)(16384*fov));put16(0x53dea4+16,16384);
    put16(0x53e05c,FOCAL);put16(0x53e05e,FOCAL);put32(0x5429d0,960);put32(0x5429d4,540);
    guest[0x504fdf]=10;
}
/* End the world pass. What the aftermath draws there is counted apart, so
 * `seen` stays the frame's replacement meshes. */
static void finish(void){
    const seen_state meshes=seen;
    clear();
    gp_weapon_fx_world_complete();
    after=seen;seen=meshes;
}
/* One shape draw at the outermost level of a game frame. */
static int draw(uint32_t r){
    clear();
    gp_weapon_fx_frame_begin(phase==GP_RENDER_GAME);
    gp_weapon_fx_shape_begin(r);
    const int held=seen.held;
    gp_weapon_fx_shape_end();
    assert(!seen.held);
    finish();
    return held;
}
/* Several shapes in one frame; returns how many were replaced. */
static int draw_all(const uint32_t *records,int count){
    int replaced=0;
    clear();
    gp_weapon_fx_frame_begin(1);
    for(int i=0;i<count;i++){
        gp_weapon_fx_shape_begin(records[i]);replaced+=seen.held;
        gp_weapon_fx_shape_end();
    }
    return replaced;
}
static uint64_t particles(void){gp_weapon_fx_stats t;gp_weapon_fx_stats_read(&t);return t.particles;}
static uint64_t ribbons(void){gp_weapon_fx_stats t;gp_weapon_fx_stats_read(&t);return t.ribbons;}

static void tables(void){
    const size_t count=sizeof gp_weapon_fx_sources/sizeof *gp_weapon_fx_sources;
    assert(count);
    for(size_t i=0;i<count;i++){
        const gp_weapon_fx_source *s=&gp_weapon_fx_sources[i];
        assert(!i||s[-1].location<s->location);       /* the lookup is a binary search */
        assert(s->kind<GP_FX_KINDS&&s->frames&&s->frame<s->frames&&s->size);
        assert(gp_weapon_fx_match(s->location,s->size)==s);
        assert(!gp_weapon_fx_match(s->location,s->size+1u));
        assert(i+1==count||s[1].location!=s->location+1u?!gp_weapon_fx_match(s->location+1u,s->size):1);
    }
    assert(!gp_weapon_fx_match(0,211));
    /* No heat is no light, and such triangles are skipped. The tracer ramps
     * are the exception: they start at the original texture's dark tail colour. */
    for(unsigned id=GP_FX_PALETTE_FIRE;id<GP_FX_PALETTES;id++)
        assert(!gp_fx_palettes[id][0][0]&&!gp_fx_palettes[id][0][1]&&!gp_fx_palettes[id][0][2]);
    for(unsigned id=GP_FX_PALETTE_TRACER_ORANGE;id<GP_FX_PALETTE_FIRE;id++)
        assert(gp_fx_palettes[id][255][0]==252&&gp_fx_palettes[id][255][1]==252&&gp_fx_palettes[id][255][2]==252);
    for(unsigned d=0;d<GP_FX_DETAILS;d++)for(unsigned a=0;a<GP_FX_ASSETS;a++){
        const gp_fx_asset *asset=&gp_fx_assets[d][a],*near=&gp_fx_assets[0][a];
        assert(asset->name&&asset->frames&&asset->layers&&asset->radius>0);
        /* Every detail of an asset is the same effect: same animation, same
         * layers with the same shading, never more vertices than the nearer one. */
        assert(!strcmp(asset->name,near->name)&&asset->frames==near->frames&&asset->loop==near->loop&&
               asset->layers==near->layers&&asset->radius==near->radius);
        for(unsigned l=0;l<asset->layers;l++){
            const gp_fx_layer *layer=&asset->layer[l],*finer=&gp_fx_assets[d?d-1:0][a].layer[l];
            assert(layer->shade==finer->shade&&layer->palette==finer->palette&&layer->flags==finer->flags&&
                   layer->gain==finer->gain&&layer->power==finer->power&&layer->floor==finer->floor&&layer->bloom==finer->bloom);
            assert(layer->vertices<=finer->vertices&&layer->triangles<=finer->triangles);
            /* Round layers differ, and the bolt's discs and sheath, which are rounds too. */
            assert(layer->shade==GP_FX_SHADE_ORB||a==GP_FX_ASSET_BOLT||layer->vertices==finer->vertices);
            /* The same size at every detail. The bolt's coarser discs are a little
             * wider, so that a disc of fewer sides gives the same light. */
            const float slack=a==GP_FX_ASSET_BOLT?.005f:.001f;
            assert(layer->radius<=finer->radius*(1.f+slack)&&layer->radius>=finer->radius*(1.f-slack));
            assert(layer->vertices&&layer->vertices<=GP_WEAPON_FX_MAX_VERTICES);
            assert(layer->triangles&&layer->triangles*3u<=GP_WEAPON_FX_MAX_INDICES);
            assert(layer->shade<=GP_FX_SHADE_NORMAL&&layer->palette<GP_FX_PALETTES);
            /* A layer that turns to the screen is a flat shape in its own XY plane. */
            assert(!(layer->flags&GP_FX_LAYER_BILLBOARD)||layer->shade==GP_FX_SHADE_FLAT);
            assert(layer->gain>0&&layer->power>0&&layer->scale>0&&layer->bloom>=0&&layer->bloom<=1&&layer->radius>0);
            assert(layer->positions&&layer->heat&&layer->indices&&!!layer->normals==(layer->shade==GP_FX_SHADE_NORMAL));
            for(unsigned i=0;i<layer->triangles*3u;i++)assert(layer->indices[i]<layer->vertices);
            /* The asset's radius bounds every frame of every layer (the off-screen test relies on it). */
            for(size_t i=0;i<(size_t)asset->frames*layer->vertices;i++){
                const int16_t *p=layer->positions+i*3;
                const float x=p[0]*layer->scale,y=p[1]*layer->scale,z=p[2]*layer->scale;
                assert(sqrtf(x*x+y*y+z*z)<=asset->radius*1.001f+1);
            }
        }
    }
    /* The hypervelocity, Firestreak and Starburst missiles (13 December 2026):
     * every shape of theirs is in the catalogue (source_of fails otherwise), and
     * the layers the runtime picks by number are where it expects them. */
    source_of(GP_FX_MISSILE_GLOW,1);source_of(GP_FX_MISSILE_GLOW,2);source_of(GP_FX_BOLT,0);source_of(GP_FX_BOLT,1);
    source_of(GP_FX_GLOW,0);source_of(GP_FX_GLOW,1);source_of(GP_FX_PARTICLE,0);source_of(GP_FX_BURST_HAZE,0);
    const gp_fx_asset *bolt=&gp_fx_assets[0][GP_FX_ASSET_BOLT],*mote=&gp_fx_assets[0][GP_FX_ASSET_MOTE];
    assert(!strcmp(bolt->name,"bolt")&&bolt->layers==3&&!bolt->loop);
    assert(!(bolt->layer[0].flags&GP_FX_LAYER_OUTSIDE)&&(bolt->layer[1].flags&GP_FX_LAYER_GLARE)&&(bolt->layer[2].flags&GP_FX_LAYER_OUTSIDE));
    /* A glow is the mote's round layer and a particle its star, which turns to the screen. */
    assert(!strcmp(mote->name,"mote")&&mote->layers==2&&mote->layer[0].shade==GP_FX_SHADE_ORB);
    assert((mote->layer[1].flags&GP_FX_LAYER_BILLBOARD)&&(mote->layer[1].flags&GP_FX_LAYER_GLARE)&&!(mote->layer[0].flags&GP_FX_LAYER_GLARE));
    /* Layer 2 of the launch puff is the ignition a Firestreak's large haze leaves out. */
    assert(gp_fx_assets[0][GP_FX_ASSET_LAUNCH_PUFF].layers>2);
}

int main(void){
    unsetenv("GP_WEAPON_FX_TRACE");unsetenv("GP_WEAPON_FX_DETAIL");
    tables();
    scene();
    const uint32_t muzzle=record(0,GP_FX_MUZZLE,0,256,DISTANCE),tracer=record(1,GP_FX_TRACER,0,364,DISTANCE),
        glow=record(2,GP_FX_MISSILE_GLOW,0,144,DISTANCE),fireball=record(3,GP_FX_FIREBALL,0,356,DISTANCE),
        haze=record(4,GP_FX_IMPACT_HAZE,0,164,DISTANCE);

    /* Original setting: nothing is drawn and nothing is held back, so every
     * original effect, the muzzle flash included, draws as the game drew it. */
    gp_weapon_fx_configure(0);assert(!gp_weapon_fx_enabled());
    assert(!draw(muzzle)&&!seen.draws);assert(!draw(tracer)&&!seen.draws);assert(!draw(fireball)&&!seen.draws);

    /* Remastered: the replacement is drawn first, additive and depth-tested
     * without writing depth, and only then are the original's packets held. */
    gp_weapon_fx_configure(1);assert(gp_weapon_fx_enabled());
    assert(draw(muzzle)&&seen.draws&&seen.triangles);
    assert(seen.material.blend==GP_BLEND_ONE_ONE&&seen.material.depth_test&&!seen.material.depth_write&&seen.material.world_haze);
    assert(draw(tracer)&&seen.draws);assert(draw(fireball)&&seen.draws);assert(draw(haze)&&seen.draws);
    gp_weapon_fx_stats stats;gp_weapon_fx_stats_read(&stats);
    assert(stats.effects==4&&stats.kinds[GP_FX_MUZZLE]==1&&stats.kinds[GP_FX_TRACER]==1&&stats.triangles);

    /* A shape the catalogue does not know, the frontend and anything after the
     * world pass are left alone. */
    put32(PAYLOAD-12,gp_weapon_fx_sources[0].location+1u);assert(!draw(muzzle)&&!seen.draws);
    put32(PAYLOAD-12,source_of(GP_FX_MUZZLE,0)->location);
    phase=GP_RENDER_FRONTEND;assert(!draw(muzzle)&&!seen.draws);phase=GP_RENDER_GAME;
    clear();gp_weapon_fx_frame_begin(1);finish();
    gp_weapon_fx_shape_begin(muzzle);assert(!seen.held&&!seen.draws);gp_weapon_fx_shape_end();

    /* If the renderer refuses the replacement, the original draws instead. */
    seen.fail=1;gp_weapon_fx_frame_begin(1);gp_weapon_fx_shape_begin(muzzle);assert(!seen.held);gp_weapon_fx_shape_end();
    gp_weapon_fx_world_complete();seen.fail=0;

    /* The original's own parts, drawn nested inside it, stay held until the
     * replaced shape itself ends, and are not replaced a second time. */
    clear();gp_weapon_fx_frame_begin(1);
    gp_weapon_fx_shape_begin(fireball);assert(seen.held);
    const int draws=seen.draws;seen.held=0;       /* let the stand-in accept a draw if one were made */
    gp_weapon_fx_shape_begin(haze);assert(seen.draws==draws);seen.held=1;
    gp_weapon_fx_shape_end();assert(seen.held);
    gp_weapon_fx_shape_end();assert(!seen.held);
    gp_weapon_fx_world_complete();

    /* The glow shape: alone it is a missile's trail; under the IR missile it is
     * the missile's engine; under anything else it is a craft's engine glow and
     * is not weapon fire. */
    assert(draw(glow)&&seen.draws);
    clear();gp_weapon_fx_frame_begin(1);gp_weapon_fx_shape_begin(tracer);gp_weapon_fx_shape_end();
    gp_weapon_fx_shape_begin(0);                  /* an unresolved parent still counts as a level */
    gp_weapon_fx_shape_begin(glow);assert(!seen.held);gp_weapon_fx_shape_end();
    put32(MODEL+2*STEP+0x0c,PARENT);put32(PARENT+0x28,0x50def0+4*7000);
    gp_weapon_fx_shape_begin(glow);assert(!seen.held);gp_weapon_fx_shape_end();
    put32(PARENT+0x28,0x50def0+4*7214);
    const int before=seen.draws;
    gp_weapon_fx_shape_begin(glow);assert(seen.held&&seen.draws>before);gp_weapon_fx_shape_end();
    gp_weapon_fx_shape_end();gp_weapon_fx_world_complete();
    put32(MODEL+2*STEP+0x0c,0);

    /* Size: a sprite-kind effect is its raw half-width (3323) times the
     * transform scale / 256, through a camera matrix that carries the field of
     * view. On the view axis the orb covers the original sprite's square. */
    gp_weapon_fx_configure(1);
    const float half=FOCAL*.5f*fov*3323.f*(144/256.f)/DISTANCE;
    assert(draw(glow)&&seen.draws==1);
    assert(fabsf(seen.brightest[0]-960)<.5f&&fabsf(seen.brightest[1]-540)<.5f);
    assert(seen.box[0]>960-half-.5f&&seen.box[2]<960+half+.5f&&seen.box[2]-seen.box[0]>2*half*.9f);
    assert(seen.box[1]>540-half-.5f&&seen.box[3]<540+half+.5f&&seen.box[3]-seen.box[1]>2*half*.9f);
    /* Place: off the view axis an orb still turns its brightest vertex to the
     * viewer, so the hot point stays on the effect's centre. A sphere there is
     * wider than the sprite by no more than 1 / cos(angle off the axis). */
    gp_weapon_fx_configure(1);
    put32(TRANSFORM+2*STEP+0x16,(uint32_t)12000);put32(TRANSFORM+2*STEP+0x16+4,(uint32_t)-7000);
    assert(draw(glow)&&seen.draws==1);
    const float centre_x=960+FOCAL*.5f*(12000*fov)/DISTANCE,centre_y=540-FOCAL*.5f*(-7000*fov)/DISTANCE;
    const float wider=half*sqrtf(12000.f*12000+7000.f*7000+(float)DISTANCE*DISTANCE)/DISTANCE+.5f;
    assert(fabsf(seen.brightest[0]-centre_x)<.75f&&fabsf(seen.brightest[1]-centre_y)<.75f);
    assert(seen.box[0]>centre_x-wider&&seen.box[2]<centre_x+wider&&seen.box[1]>centre_y-wider&&seen.box[3]<centre_y+wider);
    put32(TRANSFORM+2*STEP+0x16,0);put32(TRANSFORM+2*STEP+0x16+4,0);

    /* Detail: a round layer is drawn from a coarser version of its mesh when it
     * is small on screen. This glow's radius in pixels is
     * FOCAL / 2 * fov * 3323 * 144 / 256 / distance: 112, 34 and 17 here. Each
     * version has the same vertex at its centre, so the brightest colour is
     * the same and stays on the centre. */
    unsetenv("GP_WEAPON_FX_DETAIL");gp_weapon_fx_configure(1);
    const uint32_t depth=TRANSFORM+2*STEP+0x16+8;
    put32(depth,6000);assert(draw(glow)&&seen.draws==1);
    const size_t near_triangles=seen.triangles;const unsigned peak=seen.peak;
    assert(fabsf(seen.brightest[0]-960)<.5f&&fabsf(seen.brightest[1]-540)<.5f);
    put32(depth,20000);assert(draw(glow)&&seen.draws==1&&seen.peak==peak);
    const size_t middle_triangles=seen.triangles;
    assert(fabsf(seen.brightest[0]-960)<.5f&&fabsf(seen.brightest[1]-540)<.5f);
    put32(depth,DISTANCE);assert(draw(glow)&&seen.draws==1&&seen.peak==peak);
    const size_t far_triangles=seen.triangles;
    assert(fabsf(seen.brightest[0]-960)<.5f&&fabsf(seen.brightest[1]-540)<.5f);
    assert(near_triangles>middle_triangles&&middle_triangles>far_triangles&&far_triangles>=24);
    /* GP_WEAPON_FX_DETAIL draws every layer at one detail whatever its size. */
    setenv("GP_WEAPON_FX_DETAIL","0",1);gp_weapon_fx_configure(1);
    assert(draw(glow)&&seen.triangles>middle_triangles&&seen.peak==peak);
    setenv("GP_WEAPON_FX_DETAIL","2",1);gp_weapon_fx_configure(1);
    put32(depth,6000);assert(draw(glow)&&seen.triangles<middle_triangles&&seen.peak==peak);
    put32(depth,DISTANCE);
    unsetenv("GP_WEAPON_FX_DETAIL");gp_weapon_fx_configure(1);

    /* Only what reaches the screen is sent: every vertex of a packet belongs
     * to a triangle in it (the stand-in counts them). */
    assert(draw(fireball)&&seen.draws&&seen.unused==0);

    /* Behind the camera there is nothing to draw, and the original has nothing to show either. */
    put32(TRANSFORM+4*STEP+0x16+8,(uint32_t)-DISTANCE);assert(draw(haze)&&!seen.draws);
    put32(TRANSFORM+4*STEP+0x16+8,(uint32_t)DISTANCE);
    /* Across the near plane the triangles are cut, never projected from behind it (the stand-in checks every vertex). */
    put32(TRANSFORM+4*STEP+0x16+8,(uint32_t)300);assert(draw(haze));put32(TRANSFORM+4*STEP+0x16+8,(uint32_t)DISTANCE);

    /* The colours follow the game's Gamma Correction level as the original palettes do. */
    assert(draw(haze));const unsigned long long normal=seen.light;
    guest[0x504fdf]=16;assert(draw(haze));assert(seen.light>normal);
    guest[0x504fdf]=7;assert(draw(haze));assert(seen.light<normal);
    guest[0x504fdf]=10;assert(draw(haze));assert(seen.light==normal);

    /* Levels: low draws with the ordinary bloom gains and asks the renderer for
     * nothing; medium drives its hot layers past them and switches the glare
     * and the cast light on. */
    gp_weapon_fx_configure(1);assert(gp_weapon_fx_level()==1&&!cast.glare&&!cast.enabled&&!gp_weapon_fx_lights());
    assert(draw(muzzle)&&seen.emission>0&&seen.emission<=1);
    gp_weapon_fx_lights_apply();assert(!cast.calls);
    gp_weapon_fx_configure(2);assert(gp_weapon_fx_level()==2&&cast.glare&&cast.enabled&&gp_weapon_fx_lights());
    assert(draw(muzzle)&&seen.emission==GP_RENDER_FX_GLARE_GAIN&&seen.emission<=GP_RENDER_EMISSION_MAX);
    gp_weapon_fx_configure(7);assert(gp_weapon_fx_level()==2);
    gp_weapon_fx_configure(0);assert(!gp_weapon_fx_level()&&!cast.glare&&!cast.enabled);

    /* Cast light: at medium each effect of the frame names a light where it
     * stands, in the camera's space, and the list goes to the renderer once
     * the opaque world is complete. Effects in one place share a light. */
    gp_weapon_fx_configure(2);
    assert(draw(muzzle)&&!cast.calls);
    gp_weapon_fx_lights_apply();
    assert(cast.calls==1&&cast.count==1&&cast.lights[0].radius>0);
    assert(cast.lights[0].rgb[0]>0&&cast.lights[0].rgb[0]>=cast.lights[0].rgb[2]);       /* a warm light */
    assert(fabsf(cast.lights[0].position[0])<1&&fabsf(cast.lights[0].position[1])<1&&fabsf(cast.lights[0].position[2]-DISTANCE)<400);
    assert(cast.view.focal_x==FOCAL&&cast.view.origin_x==960&&cast.view.origin_y==540&&cast.view.near_z==256&&cast.view.far_z==1048576);
    assert(fabsf(cast.view.axis[0]-1/fov)<1e-3f&&fabsf(cast.view.axis[1]-1/fov)<1e-3f&&fabsf(cast.view.axis[2]-1)<1e-3f);
    gp_weapon_fx_lights_apply();assert(cast.calls==1);              /* a frame's lights are cast once */
    const uint32_t both[]={fireball,haze};
    put32(0x509e90,3000);                                           /* a new moment: nothing carries over */
    assert(draw_all(both,2)==2);finish();
    gp_weapon_fx_lights_apply();assert(cast.calls==2&&cast.count==1);
    /* More effects than the renderer takes: the strongest on screen are kept. */
    uint32_t many[24];
    for(int i=0;i<24;i++){
        many[i]=record(8+i,GP_FX_MUZZLE,0,256,DISTANCE);
        put32(TRANSFORM+(8+i)*STEP+0x16,(uint32_t)(i*9000));
    }
    assert(draw_all(many,24)==24);finish();
    gp_weapon_fx_lights_apply();assert(cast.calls==3&&cast.count==GP_RENDER_FX_LIGHTS);
    /* The renderer cannot cast it (its pass failed): nothing is handed over. */
    cast.enabled=0;assert(draw(muzzle));gp_weapon_fx_lights_apply();assert(cast.calls==3);

    /* Aftermath: a cannon hit throws sparks and leaves a hot spot, once, however
     * often the engine draws the hit. They live on the game clock. */
    gp_weapon_fx_configure(1);
    put32(0x509e90,10000);
    const uint32_t spike=record(5,GP_FX_SPIKE,0,256,DISTANCE);
    put16(TRANSFORM+5*STEP+16,-16384);                              /* the surface faces the camera */
    uint64_t count=particles();
    assert(draw(spike)&&seen.draws&&after.draws&&after.triangles>=8);
    assert(after.material.blend==GP_BLEND_ONE_ONE&&after.material.depth_test&&!after.material.depth_write&&after.material.world_haze);
    assert(particles()==count+10);
    const float started=after.box[2]-after.box[0];
    put32(0x509e90,10100);
    assert(draw(spike)&&particles()==count+10&&after.draws);
    assert(after.box[2]-after.box[0]>started);                     /* the sparks have flown outward */
    put32(0x509e90,10700);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(after.draws&&after.triangles<=10);                      /* the sparks are out; the hot spot still glows */
    put32(0x509e90,11000);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(!after.draws);
    /* The same hit after a while is a new hit. */
    put32(0x509e90,11600);assert(draw(spike)&&particles()==count+20);
    /* A paused game: the clock stands still and so does the aftermath. */
    assert(draw(spike)&&after.draws);const seen_state still=after;
    assert(draw(spike)&&after.triangles==still.triangles&&!memcmp(after.box,still.box,sizeof still.box));
    /* An explosion: embers and an afterglow, one set for the shapes of one blast. */
    put32(0x509e90,20000);count=particles();
    const uint32_t blast[]={fireball,record(6,GP_FX_FIREBALL,0,356,DISTANCE)};
    assert(draw_all(blast,2)==2);finish();
    assert(particles()==count+13&&after.draws);
    /* A rocket's flash throws fast sparks. */
    const uint32_t flash=record(7,GP_FX_FLASH,0,300,DISTANCE);
    count=particles();assert(draw(flash)&&particles()==count+14);
    /* A loaded game or a new mission: the clock jumps and nothing carries over. */
    put32(0x509e90,90000);clear();gp_weapon_fx_frame_begin(1);finish();assert(!after.draws);
    put32(0x509e90,500);clear();gp_weapon_fx_frame_begin(1);finish();assert(!after.draws);
    /* The frontend draws none of it. */
    put32(0x509e90,600);assert(draw(spike)&&after.draws);
    phase=GP_RENDER_FRONTEND;clear();gp_weapon_fx_frame_begin(0);finish();assert(!after.draws);phase=GP_RENDER_GAME;
    /* If the renderer refuses the aftermath it is skipped; the meshes still decide for themselves. */
    seen.fail=1;clear();gp_weapon_fx_frame_begin(1);finish();assert(!after.draws);seen.fail=0;
    /* Gravity pulls towards world -Y: in the game +Y is up (weapon_fx.c). A hit
     * on a floor, with the transform Mission 1's pad gives it, throws every
     * spark upward. While all nine are alive the slow ones have come back down
     * past the floor; with gravity the other way none ever would. This view
     * draws +Y towards the top of the screen. */
    put32(0x509e90,3000);
    const uint32_t floor_hit=record(8,GP_FX_SPIKE,0,256,DISTANCE);
    put16(TRANSFORM+8*STEP+8,0);put16(TRANSFORM+8*STEP+10,-16384);put16(TRANSFORM+8*STEP+14,16384);put16(TRANSFORM+8*STEP+16,0);
    count=particles();assert(draw(floor_hit)&&particles()==count+10&&after.draws);
    put32(0x509e90,3050);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(after.triangles==18&&after.box[1]<535&&after.box[3]<541);    /* nine sparks, all above the floor */
    for(uint32_t t=3100;t<=3250;t+=50){put32(0x509e90,t);clear();gp_weapon_fx_frame_begin(1);finish();}
    assert(after.triangles==18&&after.box[1]<515&&after.box[3]>544);    /* some still rise; some have fallen past it */

    /* The missile ribbon: trail glows one drop apart are joined, each to the
     * one before it; glows too far apart are separate trails. */
    gp_weapon_fx_configure(1);
    put32(0x509e90,30000);
    uint32_t trail[4];
    for(int i=0;i<4;i++){
        trail[i]=record(40+i,GP_FX_MISSILE_GLOW,0,144,DISTANCE);
        put32(TRANSFORM+(40+i)*STEP+0x16,(uint32_t)(i*9375));
    }
    uint64_t lengths=ribbons();
    assert(draw_all(trail,1)==1);finish();assert(ribbons()==lengths&&!after.draws);        /* one glow is no trail */
    assert(draw_all(trail,4)==4);finish();assert(ribbons()==lengths+3&&after.draws&&after.triangles>=12);
    assert(after.material.emission_gain>0&&after.material.emission_gain<1);
    put32(TRANSFORM+43*STEP+0x16,(uint32_t)(3*9375+40000));
    lengths=ribbons();assert(draw_all(trail,4)==4);finish();assert(ribbons()==lengths+2);
    put32(TRANSFORM+43*STEP+0x16,(uint32_t)(3*9375));

    /* ---- The hypervelocity, Firestreak and Starburst missiles ----
     * Each missile's glow is the one mesh in the colours of its own texture:
     * green for the hypervelocity missile, blue for the other two. */
    gp_weapon_fx_configure(1);
    put32(0x509e90,50000);
    const uint32_t green=record(16,GP_FX_MISSILE_GLOW,1,96,DISTANCE),blue=record(17,GP_FX_MISSILE_GLOW,2,132,DISTANCE);
    assert(draw(green)&&seen.draws&&seen.rgb[1]>seen.rgb[0]&&seen.rgb[1]>seen.rgb[2]);
    assert(draw(blue)&&seen.draws&&seen.rgb[2]>seen.rgb[0]&&seen.rgb[2]>seen.rgb[1]);
    /* Under the hypervelocity missile it is that missile's engine; under a craft it is left alone. */
    clear();gp_weapon_fx_frame_begin(1);gp_weapon_fx_shape_begin(0);
    put32(MODEL+16*STEP+0x0c,PARENT);put32(PARENT+0x28,0x50def0+4*7000);
    gp_weapon_fx_shape_begin(green);assert(!seen.held&&!seen.draws);gp_weapon_fx_shape_end();
    put32(PARENT+0x28,0x50def0+4*7211);
    gp_weapon_fx_shape_begin(green);assert(seen.held&&seen.draws);gp_weapon_fx_shape_end();
    gp_weapon_fx_shape_end();gp_weapon_fx_world_complete();
    put32(MODEL+16*STEP+0x0c,0);

    /* The bolt. A length of the hypervelocity missile's wake stands alone, in
     * green, and shrinks with the engine's scale. */
    put32(0x509e90,52000);
    const uint32_t wake=record(18,GP_FX_BOLT,0,220,DISTANCE);
    assert(draw(wake)&&seen.draws>=2&&seen.rgb[1]>seen.rgb[0]&&seen.rgb[1]>seen.rgb[2]);   /* from behind the sheath is edge-on and dark */
    const float wide=seen.box[2]-seen.box[0];
    assert(fabsf((seen.box[0]+seen.box[2])*.5f-960)<1&&fabsf((seen.box[1]+seen.box[3])*.5f-540)<1&&wide>8);
    put16(TRANSFORM+18*STEP+0x4a,110);put32(0x509e90,52100);
    assert(draw(wake)&&seen.draws);
    assert((seen.box[2]-seen.box[0])>wide*.4f&&(seen.box[2]-seen.box[0])<wide*.6f);
    /* From the side all three layers show: the discs, the filament and the sheath. */
    put16(TRANSFORM+18*STEP,0);put16(TRANSFORM+18*STEP+4,16384);put16(TRANSFORM+18*STEP+12,-16384);put16(TRANSFORM+18*STEP+16,0);
    put16(TRANSFORM+18*STEP+0x4a,220);put32(0x509e90,52600);
    assert(draw(wake)&&seen.draws==3&&seen.box[2]-seen.box[0]>wide*5);
    put16(TRANSFORM+18*STEP,16384);put16(TRANSFORM+18*STEP+4,0);put16(TRANSFORM+18*STEP+12,0);put16(TRANSFORM+18*STEP+16,16384);
    /* A Starburst submunition carries one as a part of itself, in blue. */
    const uint32_t carried=record(19,GP_FX_BOLT,1,550,DISTANCE);
    clear();gp_weapon_fx_frame_begin(1);gp_weapon_fx_shape_begin(0);
    gp_weapon_fx_shape_begin(carried);assert(seen.held&&seen.draws&&seen.rgb[2]>seen.rgb[0]&&seen.rgb[2]>seen.rgb[1]);gp_weapon_fx_shape_end();
    gp_weapon_fx_shape_end();gp_weapon_fx_world_complete();
    /* The engine tints the surroundings of a hypervelocity missile itself, so the bolt casts no light at medium. */
    gp_weapon_fx_configure(2);put32(0x509e90,53000);
    const int cast_before=cast.calls;
    assert(cast.enabled&&draw(wake));gp_weapon_fx_lights_apply();assert(cast.calls==cast_before);
    gp_weapon_fx_configure(1);

    /* A Firestreak's path: large white-violet glows standing alone, one drop
     * (5,469) apart. Each is the mote's round layer, and a ribbon joins them. */
    put32(0x509e90,60000);
    uint32_t drops[3];
    for(int i=0;i<3;i++){
        drops[i]=record(20+i,GP_FX_GLOW,0,164,DISTANCE);
        put32(TRANSFORM+(20+i)*STEP+0x16,(uint32_t)(i*5469));
    }
    lengths=ribbons();
    assert(draw_all(drops,3)==3&&seen.draws==3);finish();
    assert(ribbons()==lengths+2&&after.draws);
    /* As a part of something else the same glow is not weapon fire. */
    clear();gp_weapon_fx_frame_begin(1);gp_weapon_fx_shape_begin(0);
    gp_weapon_fx_shape_begin(drops[0]);assert(!seen.held&&!seen.draws);gp_weapon_fx_shape_end();
    gp_weapon_fx_shape_end();gp_weapon_fx_world_complete();
    /* Trails keep to their own kind: an IR missile's glow beside a Firestreak's is not joined to it. */
    const uint32_t lines[]={glow,drops[1]};
    lengths=ribbons();
    assert(draw_all(lines,2)==2);finish();assert(ribbons()==lengths);

    /* What a Firestreak's explosion throws: small amber and white-violet glows
     * and star-shaped bits. Each is one layer of the mote; while the engine
     * moves it, a tail follows it, and one that stands still has none. */
    put32(0x509e90,62000);
    const uint32_t amber=record(24,GP_FX_GLOW,1,32,DISTANCE),star=record(25,GP_FX_PARTICLE,0,20,DISTANCE);
    lengths=ribbons();
    assert(draw(amber)&&seen.draws==1&&seen.rgb[0]>seen.rgb[2]);
    assert(ribbons()==lengths&&!after.draws);
    put32(0x509e90,62050);put32(TRANSFORM+24*STEP+0x16,1500);          /* 30 units a millisecond */
    assert(draw(amber)&&ribbons()==lengths+1&&after.draws&&after.triangles>=2);
    assert(after.box[0]<960+FOCAL*.5f*(1500*fov)/DISTANCE);            /* the tail lies behind it */
    assert(draw(amber)&&ribbons()==lengths+2);                          /* a paused game keeps the tail */
    put32(0x509e90,62300);assert(draw(amber)&&ribbons()==lengths+2);    /* too long ago to tell a speed */
    assert(draw(star)&&seen.draws==1&&seen.emission<=1);
    const uint32_t small=record(26,GP_FX_GLOW,0,20,DISTANCE);           /* a small white-violet glow is thrown, not dropped */
    put32(0x509e90,62400);assert(draw(small));
    put32(0x509e90,62450);put32(TRANSFORM+26*STEP+0x16+4,1500);
    lengths=ribbons();assert(draw(small)&&ribbons()==lengths+1);
    /* At medium the star is driven into the glare; the round glow is not. */
    gp_weapon_fx_configure(2);put32(0x509e90,63000);
    assert(draw(star)&&seen.emission==GP_RENDER_FX_GLARE_GAIN);
    assert(draw(amber)&&seen.emission<=1);
    gp_weapon_fx_configure(1);

    /* A Starburst submunition's hit: the impact dome at the size of the
     * original's quad (2,001 against the dome's 3,012), in its blue-grey. */
    put32(0x509e90,64000);
    const uint32_t burst=record(27,GP_FX_BURST_HAZE,0,164,DISTANCE);
    assert(draw(haze)&&seen.draws);const float dome=seen.box[2]-seen.box[0];
    assert(draw(burst)&&seen.draws&&seen.rgb[2]>seen.rgb[0]);
    assert((seen.box[2]-seen.box[0])>dome*.63f&&(seen.box[2]-seen.box[0])<dome*.69f);

    /* The launch haze reused several times the size in a Firestreak's explosion has no ignition. */
    put32(0x509e90,66000);
    const uint32_t puff=record(28,GP_FX_EXHAUST_HAZE,0,124,DISTANCE),cloud=record(29,GP_FX_EXHAUST_HAZE,0,1100,DISTANCE);
    assert(draw(puff)&&seen.draws>1);const int puff_layers=seen.draws;
    assert(draw(cloud)&&seen.draws==puff_layers-1);

    /* The shock ring. Facing the viewer it is drawn in full; seen from its own
     * plane it is a thin, faint line, as the original's flat ring is. */
    put32(0x509e90,68000);
    const uint32_t ring=record(30,GP_FX_SHOCK,0,1360,DISTANCE);
    assert(draw(ring)&&seen.draws);
    const unsigned facing_peak=seen.peak;const float facing_height=seen.box[3]-seen.box[1];
    assert(facing_peak&&facing_height>100);
    put16(TRANSFORM+30*STEP+8,0);put16(TRANSFORM+30*STEP+10,-16384);put16(TRANSFORM+30*STEP+14,16384);put16(TRANSFORM+30*STEP+16,0);
    put32(0x509e90,70000);
    assert(draw(ring)&&seen.draws&&seen.peak*5<facing_peak&&seen.box[3]-seen.box[1]<facing_height*.02f);

    /* Original draws none of it, even with an aftermath still alive. */
    put32(0x509e90,40000);gp_weapon_fx_configure(1);assert(draw(spike)&&after.draws);
    gp_weapon_fx_configure(0);clear();gp_weapon_fx_frame_begin(1);finish();assert(!after.draws);

    /* Switching back to Original mid-session restores the original draws at once. */
    gp_weapon_fx_configure(0);assert(!draw(muzzle)&&!seen.draws);
    puts("weapon effects: tables, replacement rules, levels, aftermath, ribbon, missiles and cast lights hold");
    return 0;
}
