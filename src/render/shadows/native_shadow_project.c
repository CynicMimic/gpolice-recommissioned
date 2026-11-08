#include "native_shadow_project.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct gp_native_shadow_geometry {
    gp_render_vertex vertices[GP_NATIVE_SHADOW_PROJECT_VERTICES];
    uint32_t indices[GP_NATIVE_SHADOW_PROJECT_INDICES];
    size_t vertex_count,index_count;
};
typedef struct {double xyz[3],alpha;} Point;
static int transform(const int32_t world[3],const gp_native_shadow_camera *camera,
    Point *out){
    for(unsigned i=0;i<3;i++){
        double dot=0;
        for(unsigned j=0;j<3;j++)
            dot+=((double)world[j]-camera->position[j])*camera->matrix[j*3+i];
        out->xyz[i]=dot/16384.;
        if(!isfinite(out->xyz[i]))return 0;
    }
    return 1;
}
static unsigned clip_z(const Point *input,unsigned count,Point *output,
    double plane,int keep_greater){
    unsigned used=0;
    for(unsigned i=0;i<count;i++){
        const Point *a=&input[i],*b=&input[(i+1)%count];
        int in_a=keep_greater?a->xyz[2]>=plane:a->xyz[2]<=plane;
        int in_b=keep_greater?b->xyz[2]>=plane:b->xyz[2]<=plane;
        if(in_a)output[used++]=*a;
        if(in_a!=in_b){
            double t=(plane-a->xyz[2])/(b->xyz[2]-a->xyz[2]);
            Point hit;
            for(unsigned k=0;k<3;k++)hit.xyz[k]=a->xyz[k]+t*(b->xyz[k]-a->xyz[k]);
            hit.alpha=a->alpha+t*(b->alpha-a->alpha);
            hit.xyz[2]=plane;output[used++]=hit;
        }
    }
    return used;
}
gp_native_shadow_geometry *gp_native_shadow_geometry_create(void){
    return calloc(1,sizeof(gp_native_shadow_geometry));
}
void gp_native_shadow_geometry_destroy(gp_native_shadow_geometry *g){free(g);}
int gp_native_shadow_geometry_copy(gp_native_shadow_geometry *dst,
    const gp_native_shadow_geometry *src){
    if(!dst||!src||src->vertex_count>GP_NATIVE_SHADOW_PROJECT_VERTICES||
       src->index_count>GP_NATIVE_SHADOW_PROJECT_INDICES)return 0;
    if(dst!=src){
        memcpy(dst->vertices,src->vertices,src->vertex_count*sizeof *src->vertices);
        memcpy(dst->indices,src->indices,src->index_count*sizeof *src->indices);
        dst->vertex_count=src->vertex_count;dst->index_count=src->index_count;
    }
    return 1;
}
int gp_native_shadow_project_mesh(gp_native_shadow_geometry *g,
    const gp_native_shadow_mesh *mesh,const gp_native_shadow_camera *camera){
    if(!g)return 0;
    g->vertex_count=g->index_count=0;
    if(!mesh||!camera||camera->view.width<1||camera->view.height<1||
       camera->view.near_depth<=0||
       camera->view.far_depth<=camera->view.near_depth||
       !isfinite(camera->view.near_depth)||!isfinite(camera->view.far_depth)||
       camera->focal_x<=0||camera->focal_y<=0)return 0;
    const GPShadowReceiverTriangle *tri=gp_native_shadow_mesh_triangles(mesh);
    const uint8_t *alpha=gp_native_shadow_mesh_face_alpha(mesh);
    size_t count=gp_native_shadow_mesh_count(mesh);
    if(count>GP_NATIVE_SHADOW_MAX_TRIANGLES||!tri||!alpha)return 0;
    for(size_t i=0;i<count;i++){
        if(!tri[i].v[0].alpha&&!tri[i].v[1].alpha&&!tri[i].v[2].alpha)continue;
        Point start[3],near_clipped[5],far_clipped[6];
        for(unsigned j=0;j<3;j++){
            if(!transform(tri[i].v[j].xyz,camera,&start[j])){
                g->vertex_count=g->index_count=0;return 0;
            }
            start[j].alpha=tri[i].v[j].alpha;
        }
        /* The Q14 world transform returns camera coordinates in source world
         * units. OEM frame projection stores result/16 before primitive depth
         * decoding, so convert the native near/far domain back for clipping. */
        unsigned n=clip_z(start,3,near_clipped,(double)camera->view.near_depth*16.0,1);
        if(n<3)continue;
        n=clip_z(near_clipped,n,far_clipped,(double)camera->view.far_depth*16.0,0);
        if(n<3)continue;
        if(n>5||g->vertex_count+n>GP_NATIVE_SHADOW_PROJECT_VERTICES||
           g->index_count+3*(n-2)>GP_NATIVE_SHADOW_PROJECT_INDICES){
            g->vertex_count=g->index_count=0;return 0;
        }
        size_t base=g->vertex_count;
        for(unsigned j=0;j<n;j++){
            const Point *p=&far_clipped[j];double camera_z=p->xyz[2];
            double z=camera_z/16.0;
            double x=(double)camera->focal_x*p->xyz[0]/camera_z;
            double y=(double)camera->focal_y*p->xyz[1]/camera_z;
            double depth=(double)camera->view.far_depth/
                (camera->view.far_depth-camera->view.near_depth)*
                (1.0-camera->view.near_depth/z);
            gp_render_vertex *v=&g->vertices[g->vertex_count++];
            /* Preserve subpixel joins; independent integer rounding opens T seams. */
            v->x=(float)((double)camera->view.origin_x+x/2.0);
            v->y=(float)((double)camera->view.origin_y-y/2.0);
            v->depth=(float)fmax(0.,fmin(1.,depth));
            v->reciprocal_w=(float)(1.0/z);v->u=v->v=0;
            v->rgba[0]=v->rgba[1]=v->rgba[2]=0;
            v->rgba[3]=(uint8_t)lround(fmax(0.,fmin(255.,p->alpha)));
            if(!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->depth)||
               !isfinite(v->reciprocal_w)||v->reciprocal_w<=0){
                g->vertex_count=g->index_count=0;return 0;
            }
        }
        for(unsigned j=1;j+1<n;j++){
            g->indices[g->index_count++]=(uint32_t)base;
            g->indices[g->index_count++]=(uint32_t)(base+j);
            g->indices[g->index_count++]=(uint32_t)(base+j+1);
        }
    }
    return 1;
}
size_t gp_native_shadow_vertex_count(const gp_native_shadow_geometry *g){return g?g->vertex_count:0;}
size_t gp_native_shadow_index_count(const gp_native_shadow_geometry *g){return g?g->index_count:0;}
const gp_render_vertex *gp_native_shadow_vertices(const gp_native_shadow_geometry *g){return g?g->vertices:NULL;}
const uint32_t *gp_native_shadow_indices(const gp_native_shadow_geometry *g){return g?g->indices:NULL;}
int gp_native_shadow_submit(const gp_native_shadow_geometry *g){
    if(!g)return 0;
    if(!g->index_count)return 1;
    const gp_render_material material={.blend=GP_BLEND_ALPHA,.depth_test=1,.surface_decal=1};
    const uint8_t fog[3]={0,0,0};
    return gp_render_draw_material(&material,0,g->vertices,g->vertex_count,
                                   g->indices,g->index_count,1.f,fog);
}
