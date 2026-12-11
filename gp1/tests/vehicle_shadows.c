#include "shadows/vehicle_shadows.h"
#include "shadows/shadow_distance.h"
/* Inspect every archived source, including aliases in later missions. */
#include "shadows/vehicle_sources.c"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned submissions;
static double areas[512],centers[512],upper_areas[512];
gp_native_shadow_geometry *gp_native_shadow_geometry_create(void){return malloc(1);}
void gp_native_shadow_geometry_destroy(gp_native_shadow_geometry *g){free(g);}
static size_t projected;
int gp_native_shadow_project_mesh(gp_native_shadow_geometry *g,const gp_native_shadow_mesh *m,
    const gp_native_shadow_camera *c){
    assert(g&&c);projected=gp_native_shadow_mesh_count(m);
    const GPShadowReceiverTriangle *t=gp_native_shadow_mesh_triangles(m);
    double area=0,center=0,upper=0;
    for(size_t i=0;i<projected;i++){
        const int32_t *a=t[i].v[0].xyz,*b=t[i].v[1].xyz,*d=t[i].v[2].xyz;
        double triangle=fabs(((double)b[0]-a[0])*(d[2]-a[2])-((double)b[2]-a[2])*(d[0]-a[0]))/2;
        area+=triangle;center+=triangle*(a[0]+b[0]+d[0])/3.;
        if(a[1]==202&&b[1]==202&&d[1]==202)upper+=triangle;
        for(unsigned j=0;j<3;j++)assert((t[i].v[j].xyz[1]==2||t[i].v[j].xyz[1]==202)&&t[i].v[j].alpha==250);
    }
    areas[submissions]=area;centers[submissions]=area?center/area:0;upper_areas[submissions]=upper;return 1;
}
size_t gp_native_shadow_index_count(const gp_native_shadow_geometry *g){assert(g);return projected*3;}
int gp_native_shadow_submit(const gp_native_shadow_geometry *g){assert(g);submissions++;return 1;}
static void scene(gp_vehicle_shadows *s){
    gp_native_shadow_camera c={.position={0,10000,0},.matrix={16384,0,0,0,0,-16384,0,16384,0},
        .view={.origin_x=100,.origin_y=100},.focal_x=200,.focal_y=200};
    gp_vehicle_shadows_begin(s);gp_vehicle_shadows_camera(s,&c);
    /* Ground spans casters separated far beyond the old player-only radius. */
    gp_render_vertex v[]={{.x=-900,.y=1100,.reciprocal_w=.0016f},
        {.x=1100,.y=1100,.reciprocal_w=.0016f},{.x=1100,.y=-900,.reciprocal_w=.0016f},
        {.x=-900,.y=-900,.reciprocal_w=.0016f}};
    const uint32_t indices[]={0,1,2,0,2,3};gp_vehicle_shadows_surface(s,v,4,indices,6);
    submissions=0;
}
/* 100 x 100 flat quads: 20,000 receiving triangles under a very wide caster. */
static void dense_scene(gp_vehicle_shadows *s){
    gp_native_shadow_camera c={.position={0,10000,0},.matrix={16384,0,0,0,0,-16384,0,16384,0},
        .view={.origin_x=100,.origin_y=100},.focal_x=200,.focal_y=200};
    gp_vehicle_shadows_begin(s);gp_vehicle_shadows_camera(s,&c);
    const uint32_t indices[]={0,1,2,0,2,3};
    for(int z=0;z<100;z++)for(int x=0;x<100;x++){
        float x0=-900+20.f*x,y0=-900+20.f*z;
        gp_render_vertex v[]={{.x=x0,.y=y0+20,.reciprocal_w=.0016f},{.x=x0+20,.y=y0+20,.reciprocal_w=.0016f},
            {.x=x0+20,.y=y0,.reciprocal_w=.0016f},{.x=x0,.y=y0,.reciprocal_w=.0016f}};
        gp_vehicle_shadows_surface(s,v,4,indices,6);
    }
}
static unsigned stencil_calls,stencil_faces,expected_opacity=250;
static double stencil_ceiling;
static unsigned stencil_batches,batch_casters;
/* Counts casters, so per-caster assertions read as before; batches separately. */
static int stencil_draw(const gp_native_shadow_camera *c,const gp_shadow_stencil_caster *casters,size_t n,
    const gp_shadow_stencil_receiver *r,size_t total){
    assert(c&&casters&&n&&r&&total);stencil_batches++;batch_casters=(unsigned)n;
    size_t next=0;
    for(size_t k=0;k<n;k++){
        const gp_shadow_stencil_caster *a=casters+k;const double *footprint=a->footprint;
        assert(footprint[0]<=footprint[1] && footprint[2]<=footprint[3]);
        assert(a->source&&a->scale&&a->opacity==expected_opacity);
        /* Ranges are consecutive and inside the uploaded array. */
        assert(a->count&&a->first==next&&a->first+a->count<=total);next=a->first+a->count;
        stencil_calls++;stencil_faces=(unsigned)a->count;stencil_ceiling=a->ceiling;
        for(size_t i=a->first;i<a->first+a->count;i++)for(unsigned j=0;j<3;j++)assert(isfinite(r[i].v[j].world[0])&&r[i].v[j].screen[3]>0);
    }
    assert(next==total);
    return 1;
}
int main(void){
    GPShadowSilhouette *scratch=malloc(sizeof *scratch);assert(scratch);
    const int16_t identity[]={16384,0,0,0,16384,0,0,0,16384};
    const int16_t banked[]={11585,8192,-8192,0,11585,11585,11585,-8192,8192};
    const int32_t zero[]={0,0,0};
    unsigned unique=0;
    for(size_t i=0;i<sizeof sources/sizeof *sources;i++){
        const gp_vehicle_source *source=&sources[i];
        assert(gp_vehicle_source_find(source->location,source->bytes)==source);
        assert(!gp_vehicle_source_find(source->location,source->bytes+1));
        int seen=0;for(size_t j=0;j<i;j++)if(sources[j].vertices==source->vertices)seen=1;
        if(seen)continue;
        unique++;
        assert(gp_vehicle_source_select(source,UINT32_MAX)==source);
        assert(!gp_vehicle_source_select(source,source->nf));
        unsigned triangle=0;
        for(unsigned f=0;f<source->nf;f++){
            const gp_vehicle_source *piece=gp_vehicle_source_select(source,f);
            assert(piece&&piece->nv>=3&&piece->nv<=16&&piece->nt==piece->nv-2);
            assert(piece->vertices!=source->vertices&&piece->shape_scale==source->shape_scale);
            for(unsigned t=0;t<piece->nt;t++,triangle++){
                assert(triangle<source->nt);
                for(unsigned corner=0;corner<3;corner++)for(unsigned axis=0;axis<3;axis++)
                    assert(piece->vertices[piece->triangles[t][corner]][axis]==
                        source->vertices[source->triangles[triangle][corner]][axis]);
            }
        }
        assert(triangle==source->nt);
        assert(gp_shadow_silhouette_build(scratch,source->vertices,source->nv,source->triangles,source->nt,zero,identity));
        assert(gp_shadow_silhouette_build(scratch,source->vertices,source->nv,source->triangles,source->nt,zero,banked));
    }
    assert(unique>=90);assert(!gp_vehicle_source_find(0,0));free(scratch);
    const double v[][3]={{-100,0,-200},{100,0,-200},{100,0,200},{-100,0,200}};
    const uint16_t triangles[][3]={{0,1,2},{0,2,3}};
    const gp_vehicle_source source={1,1,"fixture",v,triangles,4,2};
    gp_vehicle_shadows *s=gp_vehicle_shadows_create();assert(s);
    int32_t a[]={-30000,1000,0},b[]={30000,5,0};
    scene(s);
    assert(gp_vehicle_shadows_add(s,1,&source,a,identity,256));
    assert(gp_vehicle_shadows_add(s,1,&source,a,identity,256));
    assert(gp_vehicle_shadows_add(s,2,&source,b,identity,256));
    assert(gp_vehicle_shadows_submit(s,250,0));assert(submissions==2);
    for(unsigned i=0;i<2;i++)assert(fabs(areas[i]-80000)<1);
    assert(fabs(centers[0]+30000)<1&&fabs(centers[1]-30000)<1);
    scene(s);a[0]+=1000;
    assert(gp_vehicle_shadows_add(s,1,&source,a,identity,256));
    assert(gp_vehicle_shadows_submit(s,250,0));assert(submissions==1);
    assert(fabs(centers[0]+29000)<1&&fabs(areas[0]-80000)<1);
    scene(s);
    assert(gp_vehicle_shadows_add(s,1,&source,a,identity,512));
    assert(gp_vehicle_shadows_submit(s,250,0));assert(submissions==1);
    assert(fabs(areas[0]-320000)<1);
    scene(s);assert(gp_vehicle_shadows_submit(s,250,0));assert(submissions==0);
    /* The hull is above the downward-looking camera, completely behind it;
     * its ground footprint is still visible. No hull draw is submitted. */
    scene(s);int32_t above[]={0,12000,0};
    assert(!gp_vehicle_shadows_add_offscreen(s,3,&source,above,identity,256,1999));
    assert(gp_vehicle_shadows_add_offscreen(s,3,&source,above,identity,256,2000));
    assert(gp_vehicle_shadows_seen(s,3));
    assert(gp_vehicle_shadows_submit(s,250,0)&&submissions==1&&fabs(areas[0]-80000)<1);
    scene(s);above[0]=500;
    assert(!gp_vehicle_shadows_seen(s,3));
    assert(gp_vehicle_shadows_add_offscreen(s,3,&source,above,identity,256,10000));
    assert(gp_vehicle_shadows_submit(s,250,0)&&submissions==1&&fabs(centers[0]-500)<1);
    scene(s);above[0]=200000;
    assert(!gp_vehicle_shadows_add_offscreen(s,3,&source,above,identity,256,300000));
    assert(gp_vehicle_shadows_submit(s,250,0)&&!submissions); /* No receiving geometry. */
    scene(s);above[0]=0;
    for(unsigned i=0;i<300;i++)assert(gp_vehicle_shadows_add_offscreen(s,100+i,&source,above,identity,256,10000));
    assert(gp_vehicle_shadows_submit(s,250,0)&&submissions==300);
    for(unsigned self=0;self<2;self++){
        scene(s);
        /* A small roof owned by a different vehicle receives the aircraft
         * shadow; grouping it with the caster excludes body and attachments. */
        gp_vehicle_shadows_receiver_owner(s,42);
        const gp_render_vertex roof[]={
            {.x=100-5000./9800,.y=100+5000./9800,.reciprocal_w=16./9800},
            {.x=100+5000./9800,.y=100+5000./9800,.reciprocal_w=16./9800},
            {.x=100+5000./9800,.y=100-5000./9800,.reciprocal_w=16./9800},
            {.x=100-5000./9800,.y=100-5000./9800,.reciprocal_w=16./9800}};
        const uint32_t idx[]={0,1,2,0,2,3};gp_vehicle_shadows_surface(s,roof,4,idx,6);
        const int32_t flying[]={0,1000,0};
        assert(gp_vehicle_shadows_add(s,1,&source,flying,identity,256));
        gp_vehicle_shadows_owner(s,1,self?42:17);
        assert(gp_vehicle_shadows_submit(s,250,0)&&submissions==1);
        assert(fabs(areas[0]-80000)<1&&fabs(upper_areas[0]-(self?0:10000))<1);
    }
    gp_vehicle_shadows_destroy(s);
    s=gp_vehicle_shadows_create();assert(s&&gp_vehicle_shadows_stencil(s,stencil_draw));
    scene(s);above[0]=0;
    assert(!gp_vehicle_shadows_add_offscreen(s,3,&source,above,identity,256,1999));
    assert(gp_vehicle_shadows_add_offscreen(s,3,&source,above,identity,256,2000));
    gp_vehicle_shadows_player(s,3);
    assert(gp_vehicle_shadows_submit(s,250,0));
    assert(stencil_calls==1&&stencil_faces==2&&fabs(stencil_ceiling-11998)<.001&&!submissions);
    /* A pivot-adjusted debris origin must not extend the receiving ceiling
     * above a low fragment, nor reuse another fragment's cached height bounds. */
    static const double low[4][3]={{-100,-700,-200},{100,-700,-200},{100,-700,200},{-100,-700,200}};
    gp_vehicle_source fragment=source;fragment.vertices=low;fragment.shape_scale=256;
    const int32_t fragment_origin[3]={0,1000,0};
    scene(s);assert(gp_vehicle_shadows_add(s,3,&fragment,fragment_origin,identity,256));
    assert(gp_vehicle_shadows_submit(s,250,0));
    assert(stencil_calls==2&&fabs(stencil_ceiling-298)<.001);
    /* Backend changes mid-life would alias CPU silhouette and GPU bounds caches. */
    assert(!gp_vehicle_shadows_stencil(s,NULL));
    scene(s);assert(gp_vehicle_shadows_submit(s,250,0));assert(stencil_calls==2);
    /* Same radius/opacity for drawn and unseen casters. Changing camera or
     * range invalidates eligibility without quantizing or rebuilding geometry. */
    gp_vehicle_shadows_distance(s,20000,50);
    const int32_t near[3]={0,1500,0},mid[3]={0,750,0},edge[3]={0,0,0},beyond[3]={0,-1,0};
    scene(s);assert(gp_vehicle_shadows_add(s,20,&source,near,identity,256));
    expected_opacity=250;unsigned calls=stencil_calls;assert(gp_vehicle_shadows_submit(s,250,0)&&stencil_calls==calls+1);
    scene(s);assert(gp_vehicle_shadows_add(s,20,&source,mid,identity,256));
    expected_opacity=125;calls=stencil_calls;assert(gp_vehicle_shadows_submit(s,250,0)&&stencil_calls==calls+1);
    scene(s);assert(gp_vehicle_shadows_add_offscreen(s,20,&source,mid,identity,256,10000));
    calls=stencil_calls;assert(gp_vehicle_shadows_submit(s,250,0)&&stencil_calls==calls+1);
    scene(s);assert(!gp_vehicle_shadows_add(s,20,&source,edge,identity,256));
    assert(!gp_vehicle_shadows_add(s,21,&source,beyond,identity,256));
    gp_vehicle_shadows_distance(s,10000,100);expected_opacity=250;
    assert(gp_vehicle_shadows_add(s,20,&source,edge,identity,256));
    gp_vehicle_shadows_distance(s,20000,0);scene(s);
    assert(!gp_vehicle_shadows_add(s,20,&source,near,identity,256));
    const int32_t eye[3]={0},far[3]={INT32_MAX,INT32_MIN,INT32_MAX};
    assert(gp_shadow_distance_limit(8388608,100)==8388608);
    assert(!gp_shadow_distance_limit(UINT32_MAX,100));
    assert(!gp_shadow_distance_fade(far,eye,8388608,1));
    double previous=1;
    for(int z=0;z<=10000;z++){
        int32_t p[3]={0,0,z};double alpha=gp_shadow_distance_fade(p,eye,10000,1);
        assert(alpha<=previous&&alpha>=0);previous=alpha;
    }
    gp_vehicle_shadows_destroy(s);
    /* Casters reach the renderer together, in caster order, with consecutive
     * receiver ranges in one array. */
    s=gp_vehicle_shadows_create();assert(s&&gp_vehicle_shadows_stencil(s,stencil_draw));
    scene(s);expected_opacity=250;
    const int32_t first[3]={0,1500,0},second[3]={200,1500,0},third[3]={-200,1500,0};
    assert(gp_vehicle_shadows_add(s,30,&source,first,identity,256)&&gp_vehicle_shadows_add(s,31,&source,second,identity,256)&&
        gp_vehicle_shadows_add(s,32,&source,third,identity,256));
    unsigned batches=stencil_batches;calls=stencil_calls;
    assert(gp_vehicle_shadows_submit(s,250,0)&&stencil_batches==batches+1&&batch_casters==3&&stencil_calls==calls+3);
    /* Each caster keeps its own 32,768-receiver limit. A second 20,000-triangle
     * selection does not fit beside the first, so the first batch is drawn
     * and the second caster is selected again into an empty array. */
    static const double wide[4][3]={{-4000000,0,-4000000},{4000000,0,-4000000},{4000000,0,4000000},{-4000000,0,4000000}};
    gp_vehicle_source huge=source;huge.vertices=wide;
    dense_scene(s);
    assert(gp_vehicle_shadows_add(s,40,&huge,first,identity,256)&&gp_vehicle_shadows_add(s,41,&huge,second,identity,256));
    batches=stencil_batches;calls=stencil_calls;
    assert(gp_vehicle_shadows_submit(s,250,0)&&stencil_batches==batches+2&&batch_casters==1&&stencil_calls==calls+2&&stencil_faces==20000);
    gp_vehicle_shadows_destroy(s);
    puts("Stencil casters share batches in order; each keeps its own receiver limit");
    /* Cockpit reach (docs/SHADOWS.md#cockpit-shadows): the same answer from the
     * CPU backend, which computes the footprint, and the GPU backend's cached
     * pose bounds. The fixture's footprint is +-100 by +-200 and its ceiling
     * 32 above the origin. The eye is the scene camera's. */
    const int32_t cockpit_eye[3]={0,10000,0};
    for(int gpu=0;gpu<2;gpu++){
        s=gp_vehicle_shadows_create();assert(s);
        if(gpu)assert(gp_vehicle_shadows_stencil(s,stencil_draw));
        static const struct {int32_t origin[3];int banked;uint32_t player;unsigned opacity;int near;} cases[]={
            {{2149,10500,0},0,0,250,0},{{2148,10500,0},0,0,250,1},      /* footprint edge at 2,049 and 2,048 */
            {{-2149,10500,0},0,0,250,0},{{0,10500,2249},0,0,250,0},{{0,10500,-2248},0,0,250,1},
            {{0,7919,0},0,0,250,0},{{0,7921,0},0,0,250,1},              /* ceiling 2,049 and 2,047 below */
            {{0,10500,0},0,3,250,0},{{0,10500,0},0,0,0,0},              /* the player's own; no opacity */
            {{2000,10500,0},1,0,250,1},{{2400,10500,0},1,0,250,0},      /* banked: rotated footprint */
        };
        for(size_t i=0;i<sizeof cases/sizeof *cases;i++){
            scene(s);
            assert(gp_vehicle_shadows_add(s,3,&source,cases[i].origin,cases[i].banked?banked:identity,256));
            assert(gp_vehicle_shadows_cockpit_near(s,cases[i].opacity,cases[i].player,cockpit_eye,2048)==cases[i].near);
        }
        scene(s);assert(!gp_vehicle_shadows_cockpit_near(s,250,0,cockpit_eye,2048)); /* no caster this frame */
        gp_vehicle_shadows_destroy(s);
    }
    puts("Cockpit reach: both backends agree at the footprint and ceiling edges");
    printf("%u distinct vehicle meshes: aliases, banked poses, independent distant/contact casters, deduplication, translation, scale and expiry pass\n",unique);
}
