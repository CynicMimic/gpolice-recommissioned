/* Cockpit shadows: geometry and run ordering (docs/SHADOWS.md#cockpit-shadows).
 * The clipping follows the sequel's cockpit pass (gp2/native/mission/
 * shadows.cpp and projected_shadow.hpp) operation for operation, in double
 * precision, in world coordinates relative to the camera position. */
#include "cockpit_shadows.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* A convex polygon gains at most one vertex per clipping plane. */
enum {MAXV=64};
typedef struct {double x,y,z;} V3;
typedef struct {unsigned n;V3 v[MAXV];} Poly;
typedef struct {double x,y,z,d;} Plane;
typedef struct {double lo[3],hi[3];} Box;
typedef struct {Plane side[3];double x0,x1,z0,z1;} Column;
typedef struct {Plane plane[5];double x0,x1,y0,y1,z0,z1;} Blocker;
typedef struct {gp_render_vertex screen[3];V3 rel[3];Box box;uint32_t texture;uint8_t cutout,lit,placed;} Face;
typedef struct {uint32_t face,first,n;} Piece;
typedef struct {unsigned n;int all;double x0,y0,x1,y1;double p[MAXV][2];} Outline;
typedef struct {uint32_t texture;uint8_t cutout,lit,mark;uint32_t first,count;} Item;
struct gp_cockpit_shadows {
    Face *faces;size_t faces_n,faces_cap;int failed;
    V3 *caster;size_t caster_cap;
    Column *columns;size_t columns_n,columns_cap;
    Blocker *blockers;size_t blockers_n,blockers_cap;
    Poly *fragments,*next;size_t fragments_n,fragments_cap,next_n,next_cap;
    Piece *pieces;size_t pieces_n,pieces_cap;
    gp_render_vertex *polygon;size_t polygon_n,polygon_cap;
    struct Shade {unsigned opacity;size_t first,count;} *shades;size_t shades_n,shades_cap;
    Outline *marked;size_t marked_n,marked_cap;
    Item *items;size_t items_n,items_cap;
    gp_render_vertex *stage;size_t stage_n,stage_cap;
    gp_render_vertex *out;size_t out_n,out_cap;
    gp_cockpit_shadow_draw *draws;size_t draws_n,draws_cap;
    gp_cockpit_shadow_run *runs;size_t runs_n,runs_cap;
    gp_cockpit_shadow_shade *result;size_t result_n,result_cap;
};
static int grow(void **p,size_t *capacity,size_t need,size_t size){
    if(need<=*capacity)return 1;
    size_t c=*capacity?*capacity:64;
    while(c<need){if(c>SIZE_MAX/2/size)return 0;c*=2;}
    void *q=realloc(*p,c*size);if(!q)return 0;
    *p=q;*capacity=c;return 1;
}
#define GROW(array,capacity,need) grow((void **)&(array),&(capacity),(need),sizeof *(array))
gp_cockpit_shadows *gp_cockpit_shadows_create(void){return calloc(1,sizeof(gp_cockpit_shadows));}
void gp_cockpit_shadows_destroy(gp_cockpit_shadows *s){
    if(!s)return;
    free(s->faces);free(s->caster);free(s->columns);free(s->blockers);free(s->fragments);free(s->next);
    free(s->pieces);free(s->polygon);free(s->shades);free(s->marked);free(s->items);free(s->stage);
    free(s->out);free(s->draws);free(s->runs);free(s->result);free(s);
}
void gp_cockpit_shadows_begin(gp_cockpit_shadows *s){if(s){s->faces_n=0;s->failed=0;}}

/* Camera: the forward map and the collector's exact inverse
 * (native_shadow_surfaces.c), relative to the camera position. */
typedef struct {double a[3][3],inverse[3][3],fx,fy,ox,oy,k;} Camera;
static int camera_setup(Camera *c,const gp_native_shadow_camera *k){
    if(k->focal_x<=0||k->focal_y<=0)return 0;
    double co[3][3];
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)c->a[i][j]=k->matrix[j*3+i]/16384.;
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)
        co[i][j]=c->a[(i+1)%3][(j+1)%3]*c->a[(i+2)%3][(j+2)%3]-c->a[(i+1)%3][(j+2)%3]*c->a[(i+2)%3][(j+1)%3];
    double determinant=c->a[0][0]*co[0][0]+c->a[0][1]*co[0][1]+c->a[0][2]*co[0][2];
    if(!isfinite(determinant)||fabs(determinant)<1e-8)return 0;
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)c->inverse[i][j]=co[j][i]/determinant;
    c->fx=k->focal_x;c->fy=k->focal_y;c->ox=k->view.origin_x;c->oy=k->view.origin_y;
    return 1;
}
/* A drawn point, in world units relative to the eye: its camera-space
 * position divided by the cockpit's world scale (k). */
static int unproject(const Camera *c,const gp_render_vertex *v,V3 *out){
    if(!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->reciprocal_w)||v->reciprocal_w<=0)return 0;
    double z=16./v->reciprocal_w,q[3]={(v->x-c->ox)*2.*z/c->fx/c->k,(c->oy-v->y)*2.*z/c->fy/c->k,z/c->k},p[3];
    for(unsigned i=0;i<3;i++){
        p[i]=0;for(unsigned j=0;j<3;j++)p[i]+=c->inverse[i][j]*q[j];
        if(!isfinite(p[i]))return 0;
    }
    *out=(V3){p[0],p[1],p[2]};return 1;
}
/* The cockpit extension's projection (cockpit_extension.c), of a world
 * point relative to the eye, at the cockpit's drawn scale. */
static int project(const Camera *c,V3 p,gp_render_vertex *out){
    const double r[3]={p.x*c->k,p.y*c->k,p.z*c->k};double q[3];
    for(unsigned k=0;k<3;k++){q[k]=0;for(unsigned j=0;j<3;j++)q[k]+=r[j]*c->a[k][j];}
    if(!(q[2]>1e-8))return 0;
    out->x=(float)(c->ox+c->fx*q[0]/q[2]/2.);out->y=(float)(c->oy-c->fy*q[1]/q[2]/2.);
    out->depth=0;out->reciprocal_w=(float)(16./q[2]);
    out->rgba[0]=out->rgba[1]=out->rgba[2]=0;out->rgba[3]=255;
    return isfinite(out->x)&&isfinite(out->y);
}
int gp_cockpit_shadows_capture(gp_cockpit_shadows *s,uint32_t texture,int cutout,int lit,
    const gp_render_vertex *v,size_t n,const uint32_t *indices,size_t count){
    if(!s||s->failed)return 0;
    if(!v||!indices)return 1;
    if(!GROW(s->faces,s->faces_cap,s->faces_n+count/3)){s->failed=1;return 0;}
    for(size_t i=0;i+3<=count;i+=3){
        if(indices[i]>=n||indices[i+1]>=n||indices[i+2]>=n)continue;
        Face *f=&s->faces[s->faces_n++];
        for(unsigned k=0;k<3;k++)f->screen[k]=v[indices[i+k]];
        f->texture=texture;f->cutout=!!cutout;f->lit=!!lit;f->placed=0;
    }
    return 1;
}

static double at(const Plane *p,V3 v){return p->x*v.x+p->y*v.y+p->z*v.z+p->d;}
/* projected_shadow::clip: the same arithmetic. */
static int clip(const Poly *in,const Plane *plane,double sign,Poly *out){
    out->n=0;if(!in->n)return 1;
    V3 a=in->v[in->n-1];double da=sign*at(plane,a);
    for(unsigned i=0;i<in->n;i++){
        V3 b=in->v[i];double db=sign*at(plane,b);
        if((da>=0)!=(db>=0)){
            double t=da/(da-db);if(out->n==MAXV)return 0;
            out->v[out->n++]=(V3){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),a.z+t*(b.z-a.z)};
        }
        if(db>=0){if(out->n==MAXV)return 0;out->v[out->n++]=b;}
        a=b;da=db;
    }
    return 1;
}
/* has_area3: true area, for faces that may stand vertically. */
static int area3(const Poly *p){
    for(unsigned i=1;i+1<p->n;i++){
        const double ax=p->v[i].x-p->v[0].x,ay=p->v[i].y-p->v[0].y,az=p->v[i].z-p->v[0].z;
        const double bx=p->v[i+1].x-p->v[0].x,by=p->v[i+1].y-p->v[0].y,bz=p->v[i+1].z-p->v[0].z;
        const double cx=ay*bz-az*by,cy=az*bx-ax*bz,cz=ax*by-ay*bx;
        if(cx*cx+cy*cy+cz*cz>1e-12)return 1;
    }
    return 0;
}
static int push_next(gp_cockpit_shadows *s,const Poly *p){
    if(!GROW(s->next,s->next_cap,s->next_n+1))return 0;
    s->next[s->next_n++]=*p;return 1;
}
/* subtract3: the parts of src outside a blocker's region. */
static int subtract3(gp_cockpit_shadows *s,const Poly *src,const Plane planes[5]){
    Poly overlap=*src,t;
    for(unsigned i=0;i<5;i++){
        if(!clip(&overlap,&planes[i],1,&t))return 0;
        overlap=t;if(!area3(&overlap))return push_next(s,src);
    }
    Poly inside=*src,outside;
    for(unsigned i=0;i<5;i++){
        if(!clip(&inside,&planes[i],-1,&outside))return 0;
        if(area3(&outside)&&!push_next(s,&outside))return 0;
        if(!clip(&inside,&planes[i],1,&t))return 0;
        inside=t;
    }
    return 1;
}
static int column_build(Column *c,const V3 v[3]){
    const double area=(v[1].z-v[0].z)*(v[2].x-v[0].x)-(v[1].x-v[0].x)*(v[2].z-v[0].z);
    if(fabs(area)<.0001)return 0;
    const double sign=area>0?-1:1;
    for(unsigned i=0;i<3;i++){
        const V3 u=v[i],w=v[(i+1)%3];
        const double nx=(u.z-w.z)*sign,nz=(w.x-u.x)*sign;
        c->side[i]=(Plane){nx,0,nz,-nx*u.x-nz*u.z};
    }
    c->x0=fmin(v[0].x,fmin(v[1].x,v[2].x));c->x1=fmax(v[0].x,fmax(v[1].x,v[2].x));
    c->z0=fmin(v[0].z,fmin(v[1].z,v[2].z));c->z1=fmax(v[0].z,fmax(v[1].z,v[2].z));
    return 1;
}
/* projected_shadow::Surface: the region below a world triangle (by more
 * than one unit) where the triangle lies below the ceiling. */
static int blocker_build(Blocker *b,const V3 v[3],double ceiling){
    const V3 p=v[0],q=v[1],r=v[2];
    const double dx=q.x-p.x,dz=q.z-p.z,ex=r.x-p.x,ez=r.z-p.z;
    const double area=dx*ez-dz*ex;
    if(fabs(area)<.0001)return 0; /* vertical: catches nothing falling straight down */
    const double a=((q.y-p.y)*ez-(r.y-p.y)*dz)/area;
    const double bb=(dx*(r.y-p.y)-ex*(q.y-p.y))/area;
    const double c=p.y-a*p.x-bb*p.z;
    const double sign=area>0?1:-1;
    for(unsigned i=0;i<3;i++){
        const V3 u=v[i],w=v[(i+1)%3];
        const double nx=(u.z-w.z)*sign,nz=(w.x-u.x)*sign;
        b->plane[i]=(Plane){nx,0,nz,-nx*u.x-nz*u.z};
    }
    b->plane[3]=(Plane){a,-1,bb,c-1};
    b->plane[4]=(Plane){-a,0,-bb,ceiling-c};
    b->x0=fmin(p.x,fmin(q.x,r.x));b->x1=fmax(p.x,fmax(q.x,r.x));
    b->y0=fmin(p.y,fmin(q.y,r.y));b->y1=fmax(p.y,fmax(q.y,r.y));
    b->z0=fmin(p.z,fmin(q.z,r.z));b->z1=fmax(p.z,fmax(q.z,r.z));
    return 1;
}
/* Texture coordinates of a point on a face, from its barycentric position. */
static void texcoords(const Face *f,V3 p,float *u,float *v){
    const V3 e0=f->rel[0];
    const double ab[3]={f->rel[1].x-e0.x,f->rel[1].y-e0.y,f->rel[1].z-e0.z};
    const double ac[3]={f->rel[2].x-e0.x,f->rel[2].y-e0.y,f->rel[2].z-e0.z};
    const double ap[3]={p.x-e0.x,p.y-e0.y,p.z-e0.z};
    const double n[3]={ab[1]*ac[2]-ab[2]*ac[1],ab[2]*ac[0]-ab[0]*ac[2],ab[0]*ac[1]-ab[1]*ac[0]};
    const double nn=n[0]*n[0]+n[1]*n[1]+n[2]*n[2];
    const double x1[3]={ap[1]*ac[2]-ap[2]*ac[1],ap[2]*ac[0]-ap[0]*ac[2],ap[0]*ac[1]-ap[1]*ac[0]};
    const double x2[3]={ab[1]*ap[2]-ab[2]*ap[1],ab[2]*ap[0]-ab[0]*ap[2],ab[0]*ap[1]-ab[1]*ap[0]};
    const double b=nn>0?(x1[0]*n[0]+x1[1]*n[1]+x1[2]*n[2])/nn:0,c=nn>0?(x2[0]*n[0]+x2[1]*n[1]+x2[2]*n[2])/nn:0,a=1-b-c;
    *u=(float)(a*f->screen[0].u+b*f->screen[1].u+c*f->screen[2].u);
    *v=(float)(a*f->screen[0].v+b*f->screen[1].v+c*f->screen[2].v);
}
static int add_piece(gp_cockpit_shadows *s,const Camera *camera,size_t face,const Poly *p){
    if(!GROW(s->polygon,s->polygon_cap,s->polygon_n+p->n)||!GROW(s->pieces,s->pieces_cap,s->pieces_n+1))return 0;
    const Face *f=&s->faces[face];gp_render_vertex *out=s->polygon+s->polygon_n;
    for(unsigned i=0;i<p->n;i++){
        if(!project(camera,p->v[i],&out[i]))return 1; /* at the eye: no area on screen */
        out[i].u=out[i].v=0;
        if(f->cutout||f->lit)texcoords(f,p->v[i],&out[i].u,&out[i].v);
    }
    s->pieces[s->pieces_n++]=(Piece){(uint32_t)face,(uint32_t)s->polygon_n,p->n};
    s->polygon_n+=p->n;return 1;
}

/* Run ordering. Outlines are in drawable pixels. Two convex outlines are
 * apart only when an edge of either leaves a gap of a sixteenth of a pixel,
 * wider than the rasterizer's sub-pixel snapping, so no pixel centre can fall
 * in both; touching outlines count as overlapping. */
static const double GAP=1./16;
static void outline_of(Outline *o,const gp_render_vertex *v,unsigned n,double sx,double sy){
    o->n=0;o->all=0;o->x0=o->y0=1e300;o->x1=o->y1=-1e300;
    for(unsigned i=0;i<n&&i<MAXV;i++){
        if(!(v[i].reciprocal_w>0)){o->all=1;return;}
        const double x=v[i].x*sx,y=v[i].y*sy;o->p[o->n][0]=x;o->p[o->n][1]=y;o->n++;
        o->x0=fmin(o->x0,x);o->x1=fmax(o->x1,x);o->y0=fmin(o->y0,y);o->y1=fmax(o->y1,y);
    }
}
static int separated(const Outline *a,const Outline *b){
    for(unsigned i=0;i<a->n;i++){
        const double *p=a->p[i],*q=a->p[(i+1)%a->n];
        const double nx=q[1]-p[1],ny=p[0]-q[0];
        double lo=1e300,hi=-1e300,olo=1e300,ohi=-1e300;
        for(unsigned k=0;k<a->n;k++){const double d=nx*a->p[k][0]+ny*a->p[k][1];lo=fmin(lo,d);hi=fmax(hi,d);}
        for(unsigned k=0;k<b->n;k++){const double d=nx*b->p[k][0]+ny*b->p[k][1];olo=fmin(olo,d);ohi=fmax(ohi,d);}
        const double slack=GAP*sqrt(nx*nx+ny*ny);
        if(hi+slack<=olo||ohi+slack<=lo)return 1;
    }
    return 0;
}
static int overlaps(const Outline *a,const Outline *b){
    if(a->all||b->all)return 1;
    if(a->x1+GAP<=b->x0||b->x1+GAP<=a->x0||a->y1+GAP<=b->y0||b->y1+GAP<=a->y0)return 0;
    return !separated(a,b)&&!separated(b,a);
}
static int stage(gp_cockpit_shadows *s,const gp_render_vertex *v,unsigned n,uint32_t texture,int cutout,int lit,int mark){
    const size_t triangles=n>=3?n-2:0;
    if(!triangles)return 1;
    if(!GROW(s->stage,s->stage_cap,s->stage_n+triangles*3)||!GROW(s->items,s->items_cap,s->items_n+1))return 0;
    s->items[s->items_n++]=(Item){(cutout||lit)?texture:0,(uint8_t)cutout,(uint8_t)lit,(uint8_t)mark,(uint32_t)s->stage_n,(uint32_t)(triangles*3)};
    for(unsigned i=1;i+1<n;i++){s->stage[s->stage_n++]=v[0];s->stage[s->stage_n++]=v[i];s->stage[s->stage_n++]=v[i+1];}
    return 1;
}
/* A run's clears, then its marks. Within each phase every draw writes the
 * same value, so order inside a phase does not matter: untextured triangles
 * go first in one draw, then textured ones by consecutive texture. */
static int emit_phase(gp_cockpit_shadows *s,int mark,uint32_t *draws){
    for(int textured=0;textured<2;textured++)for(size_t i=0;i<s->items_n;i++){
        const Item *it=&s->items[i];
        if(it->mark!=mark||(it->texture!=0)!=textured)continue;
        if(!GROW(s->out,s->out_cap,s->out_n+it->count))return 0;
        gp_cockpit_shadow_draw *last=s->draws_n&&*draws?&s->draws[s->draws_n-1]:NULL;
        if(!last||last->texture!=it->texture||last->cutout!=it->cutout||last->lit!=it->lit){
            if(!GROW(s->draws,s->draws_cap,s->draws_n+1))return 0;
            s->draws[s->draws_n++]=(gp_cockpit_shadow_draw){it->texture,it->cutout,it->lit,(uint32_t)s->out_n,0};
            ++*draws;last=&s->draws[s->draws_n-1];
        }
        memcpy(s->out+s->out_n,s->stage+it->first,it->count*sizeof *s->out);
        s->out_n+=it->count;last->count+=it->count;
    }
    return 1;
}
static int emit_run(gp_cockpit_shadows *s,uint32_t *runs){
    if(!s->items_n)return 1;
    uint32_t clears=0,marks=0;
    if(!emit_phase(s,0,&clears))return 0;
    if(!emit_phase(s,1,&marks))return 0;
    if(!GROW(s->runs,s->runs_cap,s->runs_n+1))return 0;
    s->runs[s->runs_n++]=(gp_cockpit_shadow_run){clears,marks};++*runs;
    s->items_n=s->stage_n=0;s->marked_n=0;return 1;
}
/* One shade's runs: replay the faces from the first one with a piece, each
 * clearing the bit, then marking its own pieces. A face whose outline
 * overlaps a piece already in the run starts a new run. A face that overlaps
 * no piece marked so far in the shade cannot change the bit and is left out. */
static int build_runs(gp_cockpit_shadows *s,const struct Shade *shade,double sx,double sy,uint32_t *runs,float bounds[4]){
    s->items_n=s->stage_n=s->marked_n=0;*runs=0;
    double all_x0=1e300,all_y0=1e300,all_x1=-1e300,all_y1=-1e300;
    bounds[0]=bounds[1]=INFINITY;bounds[2]=bounds[3]=-INFINITY;
    size_t at=shade->first,end=shade->first+shade->count;
    for(size_t fi=s->pieces[at].face;fi<s->faces_n;fi++){
        const Face *f=&s->faces[fi];
        Outline area;outline_of(&area,f->screen,3,sx,sy);
        const int has_pieces=at<end&&s->pieces[at].face==fi;
        if(!has_pieces&&!area.all&&(area.x1+GAP<=all_x0||all_x1+GAP<=area.x0||area.y1+GAP<=all_y0||all_y1+GAP<=area.y0))continue;
        for(size_t k=0;k<s->marked_n;k++)if(overlaps(&s->marked[k],&area)){if(!emit_run(s,runs))return 0;break;}
        if(!stage(s,f->screen,3,f->texture,f->cutout,0,0))return 0;
        for(;at<end&&s->pieces[at].face==fi;at++){
            const Piece *p=&s->pieces[at];const gp_render_vertex *v=s->polygon+p->first;
            if(!stage(s,v,p->n,f->texture,f->cutout,f->lit,1))return 0;
            if(!GROW(s->marked,s->marked_cap,s->marked_n+1))return 0;
            Outline *o=&s->marked[s->marked_n++];outline_of(o,v,p->n,sx,sy);
            if(o->all)all_x0=all_y0=-1e300,all_x1=all_y1=1e300;
            else{all_x0=fmin(all_x0,o->x0);all_y0=fmin(all_y0,o->y0);all_x1=fmax(all_x1,o->x1);all_y1=fmax(all_y1,o->y1);}
            for(unsigned k=0;k<p->n;k++){
                bounds[0]=fminf(bounds[0],v[k].x);bounds[1]=fminf(bounds[1],v[k].y);
                bounds[2]=fmaxf(bounds[2],v[k].x);bounds[3]=fmaxf(bounds[3],v[k].y);
            }
        }
    }
    return emit_run(s,runs);
}

int gp_cockpit_shadows_finish(gp_cockpit_shadows *s,const gp_native_shadow_camera *k,double sx,double sy,double world_scale,
    const gp_cockpit_caster *casters,size_t count,gp_cockpit_blockers blockers,void *context,
    gp_cockpit_shadow_render render,gp_cockpit_shadow_stats *stats,const char **error){
    static const char *memory="cockpit shadow allocation failed";
    if(stats)memset(stats,0,sizeof *stats);
    if(error)*error=NULL;
    if(!s)return 1;
    if(s->failed){if(error)*error=memory;return 0;}
    if(!s->faces_n||!count)return 1;
    Camera camera;if(!(world_scale>0)||!isfinite(world_scale)||!camera_setup(&camera,k))return 1;
    camera.k=world_scale;
    if(stats)stats->faces=(unsigned)s->faces_n;
    /* Faces at their world places. A face that cannot be unprojected (at or
     * behind the eye) still clears the bit where it is drawn. */
    Box cockpit={{INFINITY,INFINITY,INFINITY},{-INFINITY,-INFINITY,-INFINITY}};
    for(size_t i=0;i<s->faces_n;i++){
        Face *f=&s->faces[i];int ok=1;
        for(unsigned j=0;j<3;j++)ok&=unproject(&camera,&f->screen[j],&f->rel[j]);
        f->placed=(uint8_t)ok;
        if(!ok)continue;
        for(unsigned j=0;j<3;j++){
            const double p[3]={f->rel[j].x,f->rel[j].y,f->rel[j].z};
            for(unsigned a=0;a<3;a++){
                if(!j||p[a]<f->box.lo[a])f->box.lo[a]=p[a];
                if(!j||p[a]>f->box.hi[a])f->box.hi[a]=p[a];
            }
        }
        for(unsigned a=0;a<3;a++){cockpit.lo[a]=fmin(cockpit.lo[a],f->box.lo[a]);cockpit.hi[a]=fmax(cockpit.hi[a],f->box.hi[a]);}
    }
    if(!(cockpit.lo[0]<=cockpit.hi[0]))return 1;
    if(stats){
        for(unsigned a=0;a<3;a++){stats->box[a]=INFINITY;stats->box[a+3]=-INFINITY;}
        for(size_t i=0;i<s->faces_n;i++)if(s->faces[i].placed)for(unsigned j=0;j<3;j++){
            const V3 p=s->faces[i].rel[j];
            for(unsigned a=0;a<3;a++){
                const float q=(float)((camera.a[a][0]*p.x+camera.a[a][1]*p.y+camera.a[a][2]*p.z)*camera.k);
                stats->box[a]=fminf(stats->box[a],q);stats->box[a+3]=fmaxf(stats->box[a+3],q);
            }
        }
    }
    const double eye[3]={k->position[0],k->position[1],k->position[2]};
    s->pieces_n=s->polygon_n=s->shades_n=0;
    for(size_t ci=0;ci<count;ci++){
        const gp_cockpit_caster *c=&casters[ci];
        if(!c->opacity||!c->vertices||!c->triangles||!c->nv)continue;
        const double ceiling=c->ceiling-eye[1];
        if(cockpit.lo[1]>=ceiling)continue;
        /* The caster's vertices relative to the eye (vehicle_shadows.c). */
        if(!GROW(s->caster,s->caster_cap,c->nv)){if(error)*error=memory;return 0;}
        Box near={{INFINITY,INFINITY,INFINITY},{-INFINITY,-INFINITY,-INFINITY}};
        for(unsigned i=0;i<c->nv;i++){
            double p[3];
            for(unsigned j=0;j<3;j++){
                p[j]=c->origin[j];
                for(unsigned a=0;a<3;a++)p[j]+=c->vertices[i][a]*c->scale/256.*c->basis[a*3+j]/16384.;
                p[j]-=eye[j];
                near.lo[j]=fmin(near.lo[j],p[j]);near.hi[j]=fmax(near.hi[j],p[j]);
            }
            s->caster[i]=(V3){p[0],p[1],p[2]};
        }
        if(near.hi[0]<cockpit.lo[0]||cockpit.hi[0]<near.lo[0]||near.hi[2]<cockpit.lo[2]||cockpit.hi[2]<near.lo[2])continue;
        if(stats)stats->casters++;
        s->columns_n=0;
        for(unsigned t=0;t<c->nt;t++){
            const uint16_t *tri=c->triangles[t];
            if(tri[0]>=c->nv||tri[1]>=c->nv||tri[2]>=c->nv)continue;
            const V3 v[3]={s->caster[tri[0]],s->caster[tri[1]],s->caster[tri[2]]};
            Column column;if(!column_build(&column,v))continue;
            if(column.x1<cockpit.lo[0]||column.x0>cockpit.hi[0]||column.z1<cockpit.lo[2]||column.z0>cockpit.hi[2])continue;
            if(!GROW(s->columns,s->columns_cap,s->columns_n+1)){if(error)*error=memory;return 0;}
            s->columns[s->columns_n++]=column;
        }
        if(!s->columns_n)continue;
        /* World surfaces between the cockpit and the ceiling catch the shadow
         * first, as they do in the world. */
        s->blockers_n=0;
        if(blockers){
            double (*tri)[3][3]=NULL;size_t found=0;
            const double minx=fmax(cockpit.lo[0],near.lo[0])+eye[0],maxx=fmin(cockpit.hi[0],near.hi[0])+eye[0];
            const double minz=fmax(cockpit.lo[2],near.lo[2])+eye[2],maxz=fmin(cockpit.hi[2],near.hi[2])+eye[2];
            if(!blockers(context,minx,maxx,minz,maxz,cockpit.lo[1]+eye[1],c->ceiling,c->owner,&tri,&found))continue;
            if(!GROW(s->blockers,s->blockers_cap,found)){if(error)*error=memory;return 0;}
            for(size_t i=0;i<found;i++){
                V3 v[3];for(unsigned j=0;j<3;j++)v[j]=(V3){tri[i][j][0]-eye[0],tri[i][j][1]-eye[1],tri[i][j][2]-eye[2]};
                Blocker b;if(blocker_build(&b,v,ceiling)&&b.y1>cockpit.lo[1])s->blockers[s->blockers_n++]=b;
            }
        }
        const size_t first=s->pieces_n;
        for(size_t fi=0;fi<s->faces_n;fi++){
            const Face *f=&s->faces[fi];
            if(!f->placed||f->box.hi[0]<near.lo[0]||near.hi[0]<f->box.lo[0]||f->box.hi[2]<near.lo[2]||near.hi[2]<f->box.lo[2]||f->box.lo[1]>=ceiling)continue;
            Poly face={3,{f->rel[0],f->rel[1],f->rel[2]}},t;
            if(f->box.hi[1]>ceiling){const Plane top={0,-1,0,ceiling};clip(&face,&top,1,&t);face=t;}
            if(!area3(&face))continue;
            if(!GROW(s->fragments,s->fragments_cap,1)){if(error)*error=memory;return 0;}
            s->fragments[0]=face;s->fragments_n=1;
            for(size_t bi=0;bi<s->blockers_n&&s->fragments_n;bi++){
                const Blocker *b=&s->blockers[bi];
                if(b->y1<=f->box.lo[1]+1||b->x1<=f->box.lo[0]||b->x0>=f->box.hi[0]||b->z1<=f->box.lo[2]||b->z0>=f->box.hi[2])continue;
                s->next_n=0;
                for(size_t g=0;g<s->fragments_n;g++)if(!subtract3(s,&s->fragments[g],b->plane)){if(error)*error=memory;return 0;}
                Poly *swap=s->fragments;s->fragments=s->next;s->next=swap;
                size_t cap=s->fragments_cap;s->fragments_cap=s->next_cap;s->next_cap=cap;
                s->fragments_n=s->next_n;
            }
            for(size_t g=0;g<s->fragments_n;g++){
                const Poly *frag=&s->fragments[g];
                double x0=INFINITY,x1=-INFINITY,z0=INFINITY,z1=-INFINITY;
                for(unsigned i=0;i<frag->n;i++){x0=fmin(x0,frag->v[i].x);x1=fmax(x1,frag->v[i].x);z0=fmin(z0,frag->v[i].z);z1=fmax(z1,frag->v[i].z);}
                for(size_t ki=0;ki<s->columns_n;ki++){
                    const Column *column=&s->columns[ki];
                    if(column->x1<=x0||column->x0>=x1||column->z1<=z0||column->z0>=z1)continue;
                    /* Test the fragment against each side once. Wholly
                     * outside one side, it has nothing in this column. Inside
                     * all three, clipping would return it unchanged. */
                    int outside=0,inside=1;
                    for(unsigned side=0;side<3&&!outside;side++){
                        int any=0,all=1;
                        for(unsigned i=0;i<frag->n;i++){const int in=at(&column->side[side],frag->v[i])>=0;any|=in;all&=in;}
                        if(!any)outside=1;
                        inside&=all;
                    }
                    if(outside)continue;
                    Poly piece=*frag;
                    if(!inside){
                        for(unsigned side=0;side<3;side++){
                            if(!clip(&piece,&column->side[side],1,&t)){if(error)*error=memory;return 0;}
                            piece=t;if(piece.n<3)break;
                        }
                        if(piece.n<3||!area3(&piece))continue;
                    }
                    if(!add_piece(s,&camera,fi,&piece)){if(error)*error=memory;return 0;}
                }
            }
        }
        if(s->pieces_n>first){
            if(!GROW(s->shades,s->shades_cap,s->shades_n+1)){if(error)*error=memory;return 0;}
            s->shades[s->shades_n++]=(struct Shade){c->opacity,first,s->pieces_n-first};
        }
    }
    if(!s->shades_n)return 1;
    s->out_n=s->draws_n=s->runs_n=s->result_n=0;
    for(size_t i=0;i<s->shades_n;i++){
        uint32_t runs;float bounds[4];
        if(!build_runs(s,&s->shades[i],sx,sy,&runs,bounds)){if(error)*error=memory;return 0;}
        if(!GROW(s->result,s->result_cap,s->result_n+1)){if(error)*error=memory;return 0;}
        s->result[s->result_n++]=(gp_cockpit_shadow_shade){s->shades[i].opacity,runs,{bounds[0],bounds[1],bounds[2],bounds[3]}};
    }
    if(stats){stats->shades=(unsigned)s->result_n;stats->pieces=(unsigned)s->pieces_n;stats->runs=(unsigned)s->runs_n;stats->draws=(unsigned)s->draws_n;}
    if(!render(s->out,s->out_n,s->draws,s->draws_n,s->runs,s->runs_n,s->result,s->result_n)){
        if(error)*error="cockpit shadow draw failed";return 0;
    }
    return 1;
}
