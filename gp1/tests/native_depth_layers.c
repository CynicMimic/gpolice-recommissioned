#include "engine_live_material.h"
#include "bloom_plain_catalog.h"
#include "engine_geometry.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "native_polygon_fixture.h"
static gp_render_material captured;
static unsigned observed;
static void observe(const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t count){
    (void)v;(void)n;(void)idx;(void)count;observed++;
}
int gp_render_draw_material(const gp_render_material *m,uint32_t t,const gp_render_vertex *v,
    size_t n,const uint32_t *i,size_t ni,float vis,const uint8_t fog[3]){
    (void)t;(void)v;(void)n;(void)i;(void)ni;(void)vis;(void)fog;captured=*m;return 1;
}
int gp_render_lines_material(const gp_render_material *m,const gp_render_vertex *v,size_t n){
    (void)m;(void)v;(void)n;return 1;
}
static gp_render_material captured_fans;static size_t fan_faces;
int gp_render_draw_fans(const gp_render_material *m,uint32_t t,const gp_render_fan *f,size_t count,float vis,const uint8_t fog[3]){
    (void)t;(void)f;(void)vis;(void)fog;captured_fans=*m;fan_faces+=count;return 1;
}
/* Resident runs (12 December 2026): a group's material, resolved once, and
 * its receiver calls equal one projected draw per face, in every depth layer
 * and alpha and colour-key state. */
static void resident_run_groups(gp_engine_material_owner *owner){
    gp_render_vertex v[4]={0};const uint32_t idx[6]={0,1,2,0,2,3};const uint8_t fog[3]={0};
    const gp_render_fan fans[3]={{v,3},{v,4},{v,3}};
    for(unsigned layer=0;layer<=2;layer++)for(unsigned alpha=0;alpha<=1;alpha++)for(unsigned key=0;key<=1;key++){
        owner->state.alpha_enabled=alpha;owner->state.color_key_enabled=key;
        gp_native_material_depth_layer(layer);
        unsigned before=observed;
        for(unsigned i=0;i<3;i++)assert(gp_native_material_draw_projected(0,(int)key,v,fans[i].count,idx,(fans[i].count-2)*3,1,fog));
        const gp_render_material each=captured;const unsigned per_face=observed-before;
        before=observed;fan_faces=0;
        const gp_render_material group=gp_native_material_projected(0,(int)key);
        assert(gp_native_material_draw_projected_fans(&group,0,(int)key,fans,3,1,fog));
        assert(!memcmp(&each,&captured_fans,sizeof each)&&fan_faces==3&&observed-before==per_face);
    }
    puts("A resident run's group draw gives each face's projected material and receiver calls");
}
const char *gp_render_error(void){return "fixture";}
int gp_render_draw(gp_render_class kind,uint32_t texture,const gp_render_vertex *v,
    size_t n,const uint32_t *indices,size_t count){
    (void)kind;(void)texture;(void)v;(void)n;(void)indices;(void)count;
    assert(!"Bound polygon adapter must use the resolved material path");return 0;
}
static int write_memory(void *context,uint32_t address,const void *data,size_t size){
    (void)context;if(address>0x640000||size>0x640000-address)return 0;
    memcpy(memory+address,data,size);return 1;
}
static void polygon_depth_layers(void){
    fixture();active=1;
    const gp_oem_memory io={.read=read_memory,.write=write_memory};
    static const uint32_t entries[]={0x496530,0x4968ac,0x497368,0x49777c,0x497bac,0x497fd4};
    for(unsigned layer=0;layer<=2;layer++)for(unsigned opacity=0;opacity<=1;opacity++)
    for(unsigned i=0;i<6;i++){
        /* Exercise actual indexed/clipped adapters with the inherited OEM
         * depth test disabled, rather than calling the projected helper directly. */
        gp_engine_material_owner owner={.initialized=1};
        owner.state=(gp_engine_material_state){.known=(1u<<20)-1u,.shade_mode=1,
            .alpha_state_id=27,.src_blend=5,.dst_blend=6,.z_test=0,.z_write=1};
        gp_native_material_bind(&owner,&io);gp_native_material_depth_layer(layer);
        gp_native_material_world_observer(observe);unsigned previous=observed;
        word(0x579604,opacity);
        assert(gp_native_polygon_variant_entry(entries[i],0x600500));
        int blended=(i&1)&&opacity;
        assert(captured.blend==(blended?GP_BLEND_ALPHA:GP_BLEND_OFF));
        assert(captured.depth_test==(layer==1));
        assert(captured.depth_write==(layer==1?!blended:layer==0));
        assert(observed==previous+(layer==1&&!blended));
        assert(owner.state.z_test==0&&owner.state.z_write==1);
        gp_native_material_bind(NULL,NULL);
    }
    gp_native_material_world_observer(NULL);free(memory);memory=NULL;
    puts("All six untextured polygon adapters preserve world occlusion/receivers, blended depth and cockpit/menu layers");
}
int main(void){
    gp_engine_material_owner owner={.initialized=1};
    owner.state=(gp_engine_material_state){.known=(1u<<20)-1u,.shade_mode=2,
        .alpha_state_id=27,.src_blend=5,.dst_blend=6,.z_test=0,.z_write=1};
    gp_native_material_bind(&owner,NULL);
    gp_native_material_world_observer(observe);
    gp_render_vertex v[3]={0};uint32_t idx[3]={0,1,2};const uint8_t fog[3]={0};
    gp_native_material_depth_layer(1);
    assert(gp_native_material_draw_projected(0,0,v,3,idx,3,1,fog));
    assert(captured.depth_test&&captured.depth_write&&observed==1);
    assert(owner.state.z_test==0&&owner.state.z_write==1);
    owner.state.color_key_enabled=1;
    assert(gp_native_material_draw_projected(0,0,v,3,idx,3,1,fog));
    assert(observed==2); /* A key-enabled state without keyed texels is solid. */
    assert(gp_native_material_draw_projected(0,1,v,3,idx,3,1,fog));
    assert(observed==2);
    owner.state.alpha_enabled=1;
    assert(gp_native_material_draw_projected(0,0,v,3,idx,3,1,fog));
    assert(captured.depth_test&&!captured.depth_write&&captured.blend==GP_BLEND_ALPHA);
    gp_native_material_depth_layer(2);
    assert(gp_native_material_draw_projected(0,0,v,3,idx,3,1,fog));
    assert(!captured.depth_test&&!captured.depth_write);
    gp_native_material_depth_layer(0);
    assert(gp_native_material_draw_projected(0,0,v,3,idx,3,1,fog));
    assert(!captured.depth_test&&captured.depth_write);
    assert(observed==2);
    resident_run_groups(&owner);
    gp_native_material_world_observer(NULL);
    gp_native_material_bind(NULL,NULL);
    polygon_depth_layers();
    /* Actual indexed and clipped adapters retain the source palette selector.
     * Nested unrelated shapes and every UI/cockpit layer must reset emission. */
    fixture();active=1;
    const gp_oem_memory io={.read=read_memory,.write=write_memory};
    const uint32_t entries[]={0x496530,0x4968ac,0x497368,0x49777c,0x497bac,0x497fd4};
    const gp_bloom_plain_source *lamp=NULL;
    for(size_t i=0;i<sizeof gp_bloom_plain_sources/sizeof *gp_bloom_plain_sources;i++)
        if(gp_bloom_plain_sources[i].size==776){lamp=&gp_bloom_plain_sources[i];break;}
    assert(lamp&&lamp->count==1);
    owner=(gp_engine_material_owner){.initialized=1};
    owner.state=(gp_engine_material_state){.known=(1u<<20)-1u,.shade_mode=1,
        .alpha_state_id=27,.src_blend=5,.dst_blend=6,.z_test=0,.z_write=1};
    gp_native_material_bind(&owner,&io);
    for(unsigned layer=0;layer<=2;layer++)for(unsigned i=0;i<6;i++){
        gp_native_material_depth_layer(layer);polygon(3,254);
        word(0x610000+lamp->offsets[0],254);
        gp_native_material_shape_begin(lamp->location,lamp->size,0x610000);
        assert(gp_native_polygon_variant_entry(entries[i],0x600500));
        assert(captured.emission_gain==(layer==1?.65f:0));
        polygon(3,1);assert(gp_native_polygon_variant_entry(entries[i],0x600500));
        assert(captured.emission_gain==0);polygon(3,254);
        gp_native_material_shape_begin(0,0,0);
        assert(gp_native_polygon_variant_entry(entries[i],0x600500));assert(captured.emission_gain==0);
        gp_native_material_shape_end();
        assert(gp_native_polygon_variant_entry(entries[i],0x600500));
        assert(captured.emission_gain==(layer==1?.65f:0));
        gp_native_material_shape_end();
        assert(gp_native_polygon_variant_entry(entries[i],0x600500));assert(captured.emission_gain==0);
    }
    gp_native_material_bind(NULL,NULL);free(memory);memory=NULL;
    puts("Plain lamp source routing survives all six polygon families and nesting; housings, unknowns and overlays excluded");
    puts("World opaque/transparent depth, cockpit overlay and source-state preservation pass");
}
