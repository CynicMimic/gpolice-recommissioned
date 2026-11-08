#include "shadows/native_shadow_mesh.h"
#include "shadows/native_shadow_project.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static unsigned submits;
static int ground(void *context,const int32_t origin[3],uint32_t distance,
    GPShadowReceiverHit *out){
    (void)context;assert(origin[1]>0&&distance==200000u);
    out->y=0;out->normal[0]=0;out->normal[1]=16384;out->normal[2]=0;
    return 1;
}
int gp_render_draw_material(const gp_render_material *material,uint32_t texture,
    const gp_render_vertex *vertices,size_t vertex_count,
    const uint32_t *indices,size_t index_count,float visibility,
    const uint8_t fog[3]){
    assert(material->blend==GP_BLEND_ALPHA&&material->depth_test==1&&
           material->depth_write==0&&texture==0&&visibility==1.f&&fog);
    assert(vertex_count>0&&index_count>0&&index_count%3==0);
    for(size_t i=0;i<vertex_count;i++){
        assert(isfinite(vertices[i].x)&&isfinite(vertices[i].y));
        assert(vertices[i].depth>=0&&vertices[i].depth<=1);
        assert(vertices[i].reciprocal_w>0&&vertices[i].rgba[3]<=210);
    }
    for(size_t i=0;i<index_count;i++)assert(indices[i]<vertex_count);
    submits++;return 1;
}
int main(void){
    gp_native_shadow_mesh *mesh=gp_native_shadow_mesh_create();
    gp_native_shadow_geometry *geometry=gp_native_shadow_geometry_create();
    gp_native_shadow_geometry *snapshot=gp_native_shadow_geometry_create();
    assert(mesh&&geometry&&snapshot);
    const int32_t origin[3]={0,2000,0};
    const int16_t basis[9]={16384,0,0,0,16384,0,0,0,16384};
    assert(gp_native_shadow_mesh_prepare(mesh,GP_NATIVE_SHADOW_HAVOC,
                                         origin,basis,ground,NULL,210));
    gp_native_shadow_camera camera={.position={0,1000,-20000},
        .matrix={16384,0,0,0,16384,0,0,0,16384},
        .focal_x=320,.focal_y=240,
        .view={.width=640,.height=480,.origin_x=320,.origin_y=240,
               .near_depth=1,.far_depth=32767}};
    assert(gp_native_shadow_project_mesh(geometry,mesh,&camera));
    assert(gp_native_shadow_vertex_count(geometry)>0);
    assert(gp_native_shadow_index_count(geometry)>0);
    assert(!gp_native_shadow_geometry_copy(NULL,geometry));
    assert(gp_native_shadow_geometry_copy(snapshot,geometry));
    size_t snapshot_vertices=gp_native_shadow_vertex_count(snapshot);
    size_t snapshot_indices=gp_native_shadow_index_count(snapshot);
    gp_render_vertex first_snapshot=gp_native_shadow_vertices(snapshot)[0];
    const GPShadowReceiverTriangle *receiver=gp_native_shadow_mesh_triangles(mesh);
    int32_t first_depth=(receiver[0].v[0].xyz[2]-camera.position[2])/16;
    const gp_render_vertex *vertices=gp_native_shadow_vertices(geometry);
    assert(first_depth>0);
    /* gp_world_object_frame stores transformed camera Z / 16 in the OEM
     * projected-depth domain. The world receiver is already absolute, so its
     * depth must not inherit a queued model's translation bias. */
    assert(fabsf(vertices[0].reciprocal_w-1.0f/(float)first_depth)<1e-7f);
    float original_depth=vertices[0].depth;
    camera.view.depth_bias=5000;
    assert(gp_native_shadow_project_mesh(geometry,mesh,&camera));
    vertices=gp_native_shadow_vertices(geometry);
    assert(fabsf(vertices[0].reciprocal_w-1.0f/(float)first_depth)<1e-7f);
    assert(vertices[0].depth==original_depth);
    assert(gp_native_shadow_submit(geometry)&&submits==1);
    unsigned gradients=0;
    const uint32_t *indices=gp_native_shadow_indices(geometry);
    for(size_t i=0;i<gp_native_shadow_index_count(geometry);i+=3){
        unsigned a=vertices[indices[i]].rgba[3],b=vertices[indices[i+1]].rgba[3],
                 c=vertices[indices[i+2]].rgba[3];
        if(a!=b||a!=c)gradients++;
    }
    assert(gradients==0); /* Hard silhouette has constant opacity to its edge. */
    /* A coplanar receiver must stay one continuous projected plane, including
     * grid T junctions. Whole-pixel/Q4 rounding violates this invariant. */
    camera.position[1]=1001;
    assert(gp_native_shadow_project_mesh(geometry,mesh,&camera));
    vertices=gp_native_shadow_vertices(geometry);
    for(size_t i=0;i<gp_native_shadow_vertex_count(geometry);i++){
        double expected=camera.view.origin_y+camera.focal_y*999.*vertices[i].reciprocal_w/32.;
        assert(fabs(vertices[i].y-expected)<.0001);
    }
    camera.position[1]=1000;
    camera.view.far_depth=1250;
    assert(gp_native_shadow_project_mesh(geometry,mesh,&camera));
    assert(gp_native_shadow_index_count(geometry)>0);
    vertices=gp_native_shadow_vertices(geometry);
    for(size_t i=0;i<gp_native_shadow_vertex_count(geometry);i++)
        assert(vertices[i].rgba[3]==210);
    camera.view.far_depth=32767;
    camera.position[0]+=10000;
    assert(gp_native_shadow_project_mesh(geometry,mesh,&camera));
    assert(memcmp(&gp_native_shadow_vertices(snapshot)[0],&first_snapshot,
        sizeof first_snapshot)==0);
    camera.view.far_depth=0;
    assert(!gp_native_shadow_project_mesh(geometry,mesh,&camera));
    assert(gp_native_shadow_vertex_count(geometry)==0);
    assert(gp_native_shadow_vertex_count(snapshot)==snapshot_vertices);
    assert(gp_native_shadow_index_count(snapshot)==snapshot_indices);
    assert(memcmp(&gp_native_shadow_vertices(snapshot)[0],&first_snapshot,
        sizeof first_snapshot)==0);
    assert(gp_native_shadow_submit(snapshot)&&submits==2);
    gp_native_shadow_geometry_destroy(snapshot);
    gp_native_shadow_geometry_destroy(geometry);
    gp_native_shadow_mesh_destroy(mesh);
    puts("Native C060 world-to-screen shadow geometry and explicit blend passed");
}
