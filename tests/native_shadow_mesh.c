#include "shadows/native_shadow_mesh.h"
#include "shadows/mask.h"
#include "shadows/native_shadow_surfaces.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned queries;
static int ground(void *context,const int32_t origin[3],uint32_t distance,
    GPShadowReceiverHit *out){
    (void)context;
    assert(distance==200000u && origin[1]>500);
    out->y=origin[0]<0?500:0;
    out->normal[0]=0;out->normal[1]=16384;out->normal[2]=0;
    queries++;return 1;
}
static int absent(void *context,const int32_t origin[3],uint32_t distance,
    GPShadowReceiverHit *out){
    (void)context;(void)origin;(void)distance;(void)out;return 0;
}
int main(void){
    const double square[4][3]={{-2048,0,-2048},{2048,0,-2048},{2048,0,2048},{-2048,0,2048}};
    const uint16_t faces[2][3]={{0,1,2},{0,2,3}};
    const int32_t o[3]={0,2000,0};const int16_t b[9]={16384,0,0,0,16384,0,0,0,16384};
    GPShadowMask wide,narrow;
    assert(gp_shadow_mask_build(square,4,faces,2,o,b,&wide));
    assert(gp_shadow_mask_build_half_soft(square,4,faces,2,o,b,&narrow));
    unsigned soft_wide=0,soft_narrow=0;
    for(unsigned i=0;i<GP_SHADOW_MASK_SIDE*GP_SHADOW_MASK_SIDE;i++){
        soft_wide+=wide.alpha[i]>0&&wide.alpha[i]<255;
        soft_narrow+=narrow.alpha[i]>0&&narrow.alpha[i]<255;
    }
    assert(soft_narrow>0&&soft_narrow<soft_wide);
    assert(wide.alpha[32*65+32]==255&&narrow.alpha[32*65+32]==255);
    printf("Blur edge samples wide=%u half-width=%u\n",soft_wide,soft_narrow);

    gp_native_shadow_mesh *mesh=gp_native_shadow_mesh_create();assert(mesh);
    const int32_t origin[3]={0,2000,0};
    const int16_t basis[9]={16384,0,0,0,16384,0,0,0,16384};
    for(unsigned craft=GP_NATIVE_SHADOW_HAVOC;craft<=GP_NATIVE_SHADOW_VENOM;craft++){
        queries=0;
        assert(gp_native_shadow_mesh_prepare(mesh,craft,origin,basis,ground,NULL,250));
        size_t n=gp_native_shadow_mesh_count(mesh);
        assert(n>0&&n<=GP_NATIVE_SHADOW_MAX_TRIANGLES);
        assert(queries>0&&queries<=16000);
        const GPShadowReceiverTriangle *tri=gp_native_shadow_mesh_triangles(mesh);
        const uint8_t *alpha=gp_native_shadow_mesh_face_alpha(mesh);
        unsigned roofs=0,grounds=0,opaque=0,deep=0,feather=0;
        for(size_t i=0;i<n;i++){
            assert(alpha[i]==250);
            for(unsigned j=0;j<3;j++)assert(tri[i].v[j].alpha==250);
            if(alpha[i])opaque++;
            if(alpha[i]>=245)deep++;
            if(alpha[i]>0&&alpha[i]<200)feather++;
            int32_t y=tri[i].v[0].xyz[1];
            assert(y==502||y==2);
            for(unsigned j=1;j<3;j++)assert(tri[i].v[j].xyz[1]==y);
            if(y==502)roofs++;else grounds++;
        }
        assert(roofs&&grounds&&opaque&&deep>10&&feather==0);
        printf("craft=%u deep=%u feather=%u triangles=%zu\n",craft,deep,feather,n);
        assert(gp_native_shadow_mesh_stats(mesh)->probes==queries);
        const unsigned levels[]={0,1,80,255};
        for(unsigned k=0;k<4;k++){
            assert(gp_native_shadow_mesh_prepare(mesh,craft,origin,basis,ground,NULL,levels[k]));
            size_t hard_count=gp_native_shadow_mesh_count(mesh);
            assert(levels[k]?hard_count>0:hard_count==0);
            for(size_t i=0;i<hard_count;i++)for(unsigned j=0;j<3;j++)
                assert(gp_native_shadow_mesh_triangles(mesh)[i].v[j].alpha==levels[k]);
        }
        /* Reusing a translated union must match a fresh build off the old grid. */
        gp_native_shadow_mesh *fresh=gp_native_shadow_mesh_create();assert(fresh);
        const int32_t moved[]={123,2000,-95};
        assert(gp_native_shadow_mesh_prepare(mesh,craft,moved,basis,ground,NULL,250));
        assert(gp_native_shadow_mesh_prepare(fresh,craft,moved,basis,ground,NULL,250));
        assert(gp_native_shadow_mesh_count(mesh)==gp_native_shadow_mesh_count(fresh));
        const GPShadowReceiverTriangle *cached=gp_native_shadow_mesh_triangles(mesh),*rebuilt=gp_native_shadow_mesh_triangles(fresh);
        for(size_t i=0;i<gp_native_shadow_mesh_count(mesh);i++)for(unsigned j=0;j<3;j++){
            assert(!memcmp(cached[i].v[j].xyz,rebuilt[i].v[j].xyz,sizeof cached[i].v[j].xyz));
            assert(cached[i].v[j].alpha==rebuilt[i].v[j].alpha);
        }
        gp_native_shadow_mesh_destroy(fresh);
        assert(gp_native_shadow_mesh_prepare(mesh,craft,origin,basis,absent,NULL,210));
        assert(gp_native_shadow_mesh_count(mesh)==0);
        assert(!gp_native_shadow_mesh_prepare(mesh,0,origin,basis,ground,NULL,250));
        assert(gp_native_shadow_mesh_count(mesh)==0);
        assert(!gp_native_shadow_mesh_prepare(mesh,craft,origin,basis,ground,NULL,256));
        assert(gp_native_shadow_mesh_count(mesh)==0);
    }
    gp_native_shadow_surfaces *visible=gp_native_shadow_surfaces_create();assert(visible);
    gp_native_shadow_camera camera={.position={0,16000,0},.matrix={16384,0,0,0,0,-16384,0,16384,0},
        .view={.origin_x=100,.origin_y=100},.focal_x=200,.focal_y=200};
    gp_native_shadow_surfaces_begin(visible,&camera,origin,500);
    const gp_render_vertex roof[]={
        {.x=50,.y=150,.reciprocal_w=.001}, {.x=150,.y=150,.reciprocal_w=.001},
        {.x=150,.y=50,.reciprocal_w=.001}, {.x=50,.y=50,.reciprocal_w=.001}};
    const uint32_t idx[]={0,1,2,0,2,3};gp_native_shadow_surfaces_add(visible,roof,4,idx,6);
    assert(gp_native_shadow_mesh_prepare_visible(mesh,GP_NATIVE_SHADOW_HAVOC,origin,basis,visible,250));
    assert(gp_native_shadow_mesh_stats(mesh)->probes==0&&gp_native_shadow_mesh_count(mesh)>0);
    for(size_t i=0;i<gp_native_shadow_mesh_count(mesh);i++)for(unsigned j=0;j<3;j++){
        assert(gp_native_shadow_mesh_triangles(mesh)[i].v[j].xyz[1]==2);
        assert(gp_native_shadow_mesh_triangles(mesh)[i].v[j].alpha==250);
    }
    gp_native_shadow_surfaces_destroy(visible);
    gp_native_shadow_mesh_destroy(mesh);
    puts("Native C060 Havoc/Venom bounded roof-ground receiver mesh passed");
}
