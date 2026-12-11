#include "native_shadow_mesh.h"
#include "models.h"
#include "mask.h"
#include "silhouette.h"
#include "native_shadow_surfaces.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct gp_native_shadow_mesh {
    GPShadowMask mask;
    GPShadowSilhouette silhouette;
    unsigned silhouette_craft;
    int32_t silhouette_origin[3];
    int16_t silhouette_basis[9];
    GPShadowReceiverScratch scratch;
    GPShadowReceiverTriangle triangles[GP_NATIVE_SHADOW_MAX_TRIANGLES];
    GPShadowReceiverTriangle hard[GP_NATIVE_SHADOW_MAX_TRIANGLES];
    uint8_t alpha[GP_NATIVE_SHADOW_MAX_TRIANGLES];
    GPShadowReceiverStats stats;
    size_t count;
};
typedef struct {
    gp_native_shadow_query query;
    void *context;
    int32_t top;
} Query;
static int receiver(void *opaque,int32_t x,int32_t z,GPShadowReceiverHit *out){
    Query *query=opaque;
    int32_t point[3]={x,query->top,z};
    int found=query->query(query->context,point,200000u,out);
    if(found==1){
        if(out->y>INT32_MAX-2)return -1;
        out->y+=2; /* C060 surface bias. */
    }
    return found;
}
/* The coarse mask selects collision probes only. Clip their resulting planes
 * to the exact source-mesh union; no raster grid defines the visible edge. */
static int silhouette_receivers(gp_native_shadow_mesh *mesh,unsigned opacity){
    size_t used=0;
    for(size_t i=0;i<mesh->count;i++){
        double p[3][3];
        for(unsigned j=0;j<3;j++)for(unsigned k=0;k<3;k++)p[j][k]=mesh->triangles[i].v[j].xyz[k];
        if(!gp_shadow_silhouette_receive(&mesh->silhouette,p,INFINITY,0,opacity,
            mesh->hard,GP_NATIVE_SHADOW_MAX_TRIANGLES,&used)){mesh->count=0;return 0;}
    }
    memcpy(mesh->triangles,mesh->hard,used*sizeof *mesh->triangles);
    memset(mesh->alpha,(int)opacity,used);mesh->count=used;return 1;
}
gp_native_shadow_mesh *gp_native_shadow_mesh_create(void){
    return calloc(1,sizeof(gp_native_shadow_mesh));
}
void gp_native_shadow_mesh_destroy(gp_native_shadow_mesh *mesh){free(mesh);}
static int prepare(gp_native_shadow_mesh *mesh,unsigned craft,
    const int32_t player_origin[3],const int16_t player_basis[9],
    gp_native_shadow_query query,void *query_context,unsigned opacity,
    const gp_native_shadow_surfaces *visible){
    const GPShadowSource *source=craft==GP_NATIVE_SHADOW_HAVOC?&havoc_source:
        craft==GP_NATIVE_SHADOW_VENOM?&venom_source:NULL;
    GPShadowReceiverOptions options={2,4,8192,16000};
    GPShadowReceiverResult status;
    Query context={query,query_context,0};
    double top=0;
    size_t count=0;
    if(!mesh)return 0;
    mesh->count=0;
    memset(&mesh->stats,0,sizeof mesh->stats);
    if(!source||!player_origin||!player_basis||(!query&&!visible)||opacity>255)return 0;
    if(!visible&&!gp_shadow_mask_build(source->v,source->nv,source->t,source->nt,
                             player_origin,player_basis,&mesh->mask))return 0;
    if(mesh->silhouette_craft==craft&&!memcmp(mesh->silhouette_basis,player_basis,sizeof mesh->silhouette_basis)){
        /* Translation does not change the union: retain its exact edges. */
        double dx=(double)player_origin[0]-mesh->silhouette_origin[0];
        double dz=(double)player_origin[2]-mesh->silhouette_origin[2];
        for(size_t i=0;i<mesh->silhouette.count;i++)for(unsigned j=0;j<4;j++){
            mesh->silhouette.pieces[i].p[j][0]+=dx;mesh->silhouette.pieces[i].p[j][1]+=dz;
        }
    }else{
        mesh->silhouette_craft=0;
        if(!gp_shadow_silhouette_build(&mesh->silhouette,source->v,source->nv,source->t,source->nt,
                                     player_origin,player_basis))return 0;
        mesh->silhouette_craft=craft;memcpy(mesh->silhouette_basis,player_basis,sizeof mesh->silhouette_basis);
    }
    memcpy(mesh->silhouette_origin,player_origin,sizeof mesh->silhouette_origin);
    if(visible)return gp_native_shadow_mesh_receive_surfaces(mesh,visible,opacity);
    for(unsigned i=0;i<source->nv;i++){
        double y=(source->v[i][0]*player_basis[1]+
                  source->v[i][1]*player_basis[4]+
                  source->v[i][2]*player_basis[7])/16384.;
        if(y>top)top=y;
    }
    double initial=(double)player_origin[1]+ceil(top)+32.;
    if(!isfinite(initial)||initial<INT32_MIN||initial>INT32_MAX)return 0;
    context.top=(int32_t)initial;
    status=gp_shadow_receiver_mesh(&mesh->mask,&options,receiver,&context,
        mesh->triangles,GP_NATIVE_SHADOW_MAX_TRIANGLES,&count,
        &mesh->scratch,&mesh->stats);
    if(status!=GP_SHADOW_RECEIVER_OK)return 0;
    if(getenv("GP_SHADOW_TRACE")){static unsigned reports;if(reports++<3){
        int32_t lo=INT32_MAX,hi=INT32_MIN;
        for(size_t i=0;i<count;i++)for(unsigned j=0;j<3;j++){
            int32_t y=mesh->triangles[i].v[j].xyz[1];if(y<lo)lo=y;if(y>hi)hi=y;
        }
        fprintf(stderr,"[native-shadow-receiver] y=%d..%d craft_y=%d\n",lo,hi,player_origin[1]);
    }}
    mesh->count=count;return silhouette_receivers(mesh,opacity);
}
int gp_native_shadow_mesh_prepare(gp_native_shadow_mesh *mesh,unsigned craft,
    const int32_t origin[3],const int16_t basis[9],gp_native_shadow_query query,void *context,unsigned opacity){
    return prepare(mesh,craft,origin,basis,query,context,opacity,NULL);
}
int gp_native_shadow_mesh_prepare_visible(gp_native_shadow_mesh *mesh,unsigned craft,
    const int32_t origin[3],const int16_t basis[9],const gp_native_shadow_surfaces *visible,unsigned opacity){
    return prepare(mesh,craft,origin,basis,NULL,NULL,opacity,visible);
}
size_t gp_native_shadow_mesh_count(const gp_native_shadow_mesh *mesh){return mesh?mesh->count:0;}
const GPShadowReceiverTriangle *gp_native_shadow_mesh_triangles(const gp_native_shadow_mesh *mesh){
    return mesh?mesh->triangles:NULL;
}
const uint8_t *gp_native_shadow_mesh_face_alpha(const gp_native_shadow_mesh *mesh){
    return mesh?mesh->alpha:NULL;
}
const GPShadowReceiverStats *gp_native_shadow_mesh_stats(const gp_native_shadow_mesh *mesh){
    return mesh?&mesh->stats:NULL;
}

int gp_native_shadow_craft_bounds(unsigned craft,int16_t low[3],int16_t high[3]){
    const GPShadowSource *source=craft==GP_NATIVE_SHADOW_HAVOC?&havoc_source:craft==GP_NATIVE_SHADOW_VENOM?&venom_source:NULL;
    if(!source||!source->nv)return 0;
    for(int k=0;k<3;k++){
        double lo=INFINITY,hi=-INFINITY;
        for(unsigned i=0;i<source->nv;i++){lo=fmin(lo,source->v[i][k]);hi=fmax(hi,source->v[i][k]);}
        low[k]=(int16_t)floor(lo);high[k]=(int16_t)ceil(hi);
    }
    return 1;
}
double gp_native_shadow_caster_floor(unsigned craft,const int32_t origin[3],const int16_t basis[9]){
    const GPShadowSource *source=craft==GP_NATIVE_SHADOW_HAVOC?&havoc_source:craft==GP_NATIVE_SHADOW_VENOM?&venom_source:NULL;
    if(!source||!origin||!basis)return -INFINITY;
    double low=INFINITY;
    for(unsigned i=0;i<source->nv;i++){
        double y=origin[1]+(source->v[i][0]*basis[1]+source->v[i][1]*basis[4]+source->v[i][2]*basis[7])/16384.;
        low=fmin(low,y);
    }
    return low-2.; /* Ownership now excludes the caster; retain only a small contact gap. */
}

int gp_native_shadow_mesh_receive_surfaces(gp_native_shadow_mesh *mesh,
    const gp_native_shadow_surfaces *surfaces,unsigned opacity){
    if(!mesh)return 0;
    size_t count=0;
    if(!gp_native_shadow_surfaces_silhouette_first(surfaces,&mesh->silhouette,opacity,mesh->triangles,
                                     GP_NATIVE_SHADOW_MAX_TRIANGLES,&count))return 0;
    mesh->count=count;memset(mesh->alpha,(int)opacity,count);
    return 1;
}
int gp_native_shadow_mesh_receive_shape(gp_native_shadow_mesh *mesh,
    const gp_native_shadow_surfaces *surfaces,const GPShadowSilhouette *shape,
    double ceiling,unsigned opacity){
    if(!mesh)return 0;
    mesh->count=0;
    size_t count=0;
    if(!gp_native_shadow_surfaces_receive_first(surfaces,shape,ceiling,opacity,mesh->triangles,
        GP_NATIVE_SHADOW_MAX_TRIANGLES,&count))return 0;
    mesh->count=count;memset(mesh->alpha,(int)opacity,count);return 1;
}
