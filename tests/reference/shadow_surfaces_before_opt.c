/* Frozen c2ecca2 implementation: exact-output optimization oracle. */
#include "shadow_surfaces_before_opt.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
/* Only opaque, nonvertical triangles near the current caster are retained.
 * Unproject the submitted RHW/XY, so receiver planes match the visible mesh,
 * including its original fixed-point transform and projection rounding. */
enum { CAPACITY=4096 };
typedef struct {double p[3][3],normal[3],area,minx,maxx,minz,maxz;} Surface;
struct reference_surfaces {
    gp_native_shadow_camera camera;
    double inverse[3][3],ceiling,x,z,radius;
    size_t count,capacity;int valid,overflow;
    Surface surfaces[];
};
static reference_surfaces *create(size_t capacity){
    reference_surfaces *s=calloc(1,sizeof *s+capacity*sizeof(Surface));
    if(s)s->capacity=capacity;
    return s;
}
reference_surfaces *reference_surfaces_create(void){return create(CAPACITY);}
reference_surfaces *reference_surfaces_create_scene(void){return create(32768);}
void reference_surfaces_destroy(reference_surfaces *s){free(s);}
void reference_surfaces_begin(reference_surfaces *s,
    const gp_native_shadow_camera *c,const int32_t caster[3],double ceiling){
    if(!s)return;
    s->count=0;s->valid=s->overflow=0;
    if(!c||!caster||!isfinite(ceiling)||c->focal_x<=0||c->focal_y<=0)return;
    double a[3][3],co[3][3];
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)a[i][j]=c->matrix[j*3+i]/16384.;
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)
        co[i][j]=a[(i+1)%3][(j+1)%3]*a[(i+2)%3][(j+2)%3]-a[(i+1)%3][(j+2)%3]*a[(i+2)%3][(j+1)%3];
    double determinant=a[0][0]*co[0][0]+a[0][1]*co[0][1]+a[0][2]*co[0][2];
    if(!isfinite(determinant)||fabs(determinant)<1e-8)return;
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)s->inverse[i][j]=co[j][i]/determinant;
    s->camera=*c;s->ceiling=ceiling;s->x=caster[0];s->z=caster[2];s->radius=16000;s->valid=1;
}
void reference_surfaces_begin_scene(reference_surfaces *s,const gp_native_shadow_camera *c){
    const int32_t origin[3]={0};
    reference_surfaces_begin(s,c,origin,1e8);
    if(s)s->radius=1e8;
}
static int unproject(const reference_surfaces *s,const gp_render_vertex *v,double p[3]){
    if(!isfinite(v->reciprocal_w)||v->reciprocal_w<=0)return 0;
    double z=16./v->reciprocal_w;
    double q[3]={(v->x-s->camera.view.origin_x)*2.*z/s->camera.focal_x,
        (s->camera.view.origin_y-v->y)*2.*z/s->camera.focal_y,z};
    for(unsigned i=0;i<3;i++){
        p[i]=s->camera.position[i];
        for(unsigned j=0;j<3;j++)p[i]+=s->inverse[i][j]*q[j];
        if(!isfinite(p[i])||fabs(p[i])>0x700000)return 0;
    }
    return 1;
}
void reference_surfaces_add(reference_surfaces *s,
    const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t count){
    if(!s||!s->valid||s->overflow||!v||!idx)return;
    /* World callbacks submit bounded faces, commonly quads. Reuse each
     * unprojection across their fan triangles. */
    double points[256][3];unsigned char usable[256];
    if(n>256)return;
    for(size_t i=0;i<n;i++)usable[i]=(unsigned char)unproject(s,&v[i],points[i]);
    for(size_t i=0;i+2<count;i+=3){
        Surface t={0};int valid=1;
        for(unsigned j=0;j<3;j++){
            if(idx[i+j]>=n||!usable[idx[i+j]]){valid=0;break;}
            memcpy(t.p[j],points[idx[i+j]],sizeof t.p[j]);
        }
        if(!valid)continue;
        t.minx=t.maxx=t.p[0][0];t.minz=t.maxz=t.p[0][2];
        double miny=t.p[0][1];
        for(unsigned j=1;j<3;j++){
            t.minx=fmin(t.minx,t.p[j][0]);t.maxx=fmax(t.maxx,t.p[j][0]);
            t.minz=fmin(t.minz,t.p[j][2]);t.maxz=fmax(t.maxz,t.p[j][2]);miny=fmin(miny,t.p[j][1]);
        }
        if(miny>=s->ceiling||t.maxx<s->x-s->radius||t.minx>s->x+s->radius||t.maxz<s->z-s->radius||t.minz>s->z+s->radius)continue;
        double a[3],b[3];for(unsigned j=0;j<3;j++){a[j]=t.p[1][j]-t.p[0][j];b[j]=t.p[2][j]-t.p[0][j];}
        for(unsigned j=0;j<3;j++)t.normal[j]=a[(j+1)%3]*b[(j+2)%3]-a[(j+2)%3]*b[(j+1)%3];
        double length=sqrt(t.normal[0]*t.normal[0]+t.normal[1]*t.normal[1]+t.normal[2]*t.normal[2]);
        if(length<1e-6||fabs(t.normal[1])<length*1e-4)continue;
        t.area=-t.normal[1];
        double sign=t.normal[1]<0?-1:1;
        for(unsigned j=0;j<3;j++)t.normal[j]*=sign/length;
        if(s->count==s->capacity){s->count=0;s->overflow=1;return;}
        s->surfaces[s->count++]=t;
    }
}
size_t reference_surfaces_count(const reference_surfaces *s){return s?s->count:0;}
int reference_surfaces_query(void *opaque,const int32_t origin[3],uint32_t distance,GPShadowReceiverHit *hit){
    reference_surfaces *s=opaque;
    if(!s||!s->valid||s->overflow||!origin||!hit)return 0;
    double highest=-INFINITY;const Surface *best=NULL;
    for(size_t i=0;i<s->count;i++){
        const Surface *t=&s->surfaces[i];double x=origin[0],z=origin[2];
        if(x<t->minx||x>t->maxx||z<t->minz||z>t->maxz)continue;
        double dx=x-t->p[0][0],dz=z-t->p[0][2];
        double u=(dx*(t->p[2][2]-t->p[0][2])-dz*(t->p[2][0]-t->p[0][0]))/t->area;
        double v=((t->p[1][0]-t->p[0][0])*dz-(t->p[1][2]-t->p[0][2])*dx)/t->area;
        if(u<-.000001||v<-.000001||u+v>1.000001)continue;
        double y=t->p[0][1]+u*(t->p[1][1]-t->p[0][1])+v*(t->p[2][1]-t->p[0][1]);
        if(y>=s->ceiling||y>origin[1]||origin[1]-y>distance||y<=highest)continue;
        highest=y;best=t;
    }
    if(!best)return 0;
    hit->y=(int32_t)lround(highest);
    for(unsigned j=0;j<3;j++)hit->normal[j]=(int16_t)lround(best->normal[j]*16384.);
    return 1;
}

/* Clip each visible receiver to the mask cells instead of sampling a surface
 * discontinuity and dropping a whole cell. Depth testing selects the visible
 * receiver where projected layers overlap. */
typedef struct {double p[3];} ClipPoint;
static unsigned clip(const ClipPoint *in,unsigned n,ClipPoint *out,unsigned axis,double edge,int greater){
    unsigned used=0;
    for(unsigned i=0;i<n;i++){
        const ClipPoint *a=&in[i],*b=&in[(i+1)%n];
        int ia=greater?a->p[axis]>=edge:a->p[axis]<=edge;
        int ib=greater?b->p[axis]>=edge:b->p[axis]<=edge;
        if(ia)out[used++]=*a;
        if(ia!=ib){double t=(edge-a->p[axis])/(b->p[axis]-a->p[axis]);
            ClipPoint p;for(unsigned j=0;j<3;j++)p.p[j]=a->p[j]+t*(b->p[j]-a->p[j]);
            p.p[axis]=edge;out[used++]=p;
        }
    }
    return used;
}
int reference_surfaces_mesh(const reference_surfaces *s,const GPShadowMask *mask,unsigned opacity,
    GPShadowReceiverTriangle *out,size_t capacity,size_t *count){
    if(count)*count=0;
    if(!s||!s->valid||s->overflow||!mask||opacity>255||!out||!count)return 0;
    size_t used=0;
    for(size_t i=0;i<s->count;i++){
        const Surface *t=&s->surfaces[i];
        int x0=(int)fmax(0,floor((t->minx-mask->x)/GP_SHADOW_MASK_STEP));
        int x1=(int)fmin(63,floor((t->maxx-mask->x)/GP_SHADOW_MASK_STEP));
        int z0=(int)fmax(0,floor((t->minz-mask->z)/GP_SHADOW_MASK_STEP));
        int z1=(int)fmin(63,floor((t->maxz-mask->z)/GP_SHADOW_MASK_STEP));
        for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++){
            const uint8_t *a=&mask->alpha[z*GP_SHADOW_MASK_SIDE+x];
            if(!(a[0]|a[1]|a[65]|a[66]))continue;
            double left=mask->x+x*GP_SHADOW_MASK_STEP,top=mask->z+z*GP_SHADOW_MASK_STEP;
            ClipPoint p[12],q[12];for(unsigned j=0;j<3;j++)memcpy(p[j].p,t->p[j],sizeof p[j].p);
            unsigned n=clip(p,3,q,0,left,1);
            n=clip(q,n,p,0,left+GP_SHADOW_MASK_STEP,0);
            n=clip(p,n,q,2,top,1);
            n=clip(q,n,p,2,top+GP_SHADOW_MASK_STEP,0);
            n=clip(p,n,q,1,s->ceiling-1,0);
            if(n<3)continue;
            GPShadowReceiverVertex vertices[12];
            for(unsigned j=0;j<n;j++){
                double u=fmax(0,fmin(1,(q[j].p[0]-left)/GP_SHADOW_MASK_STEP));
                double v=fmax(0,fmin(1,(q[j].p[2]-top)/GP_SHADOW_MASK_STEP));
                double alpha=(1-v)*((1-u)*a[0]+u*a[1])+v*((1-u)*a[65]+u*a[66]);
                for(unsigned k=0;k<3;k++)vertices[j].xyz[k]=(int32_t)lround(q[j].p[k]);
                vertices[j].xyz[1]+=2;
                vertices[j].alpha=(uint8_t)lround(alpha*opacity/255.);
            }
            for(unsigned j=1;j+1<n;j++){
                const int32_t *a0=vertices[0].xyz,*b=vertices[j].xyz,*c=vertices[j+1].xyz;
                double area=((double)b[0]-a0[0])*(c[2]-a0[2])-((double)b[2]-a0[2])*(c[0]-a0[0]);
                if(fabs(area)<1)continue;
                if(used==capacity)return 0;
                out[used++]=(GPShadowReceiverTriangle){{vertices[0],vertices[j],vertices[j+1]}};
            }
        }
    }
    *count=used;return 1;
}

int reference_surfaces_silhouette(const reference_surfaces *s,const GPShadowSilhouette *shape,
    unsigned opacity,GPShadowReceiverTriangle *out,size_t capacity,size_t *count){
    return reference_surfaces_receive(s,shape,s?s->ceiling:0,opacity,out,capacity,count);
}
int reference_surfaces_receive(const reference_surfaces *s,const GPShadowSilhouette *shape,
    double ceiling,unsigned opacity,GPShadowReceiverTriangle *out,size_t capacity,size_t *count){
    if(count)*count=0;
    if(!s||!s->valid||s->overflow||!shape||!out||!count||opacity>255)return 0;
    size_t used=0;
    double minx=INFINITY,maxx=-INFINITY,minz=INFINITY,maxz=-INFINITY;
    for(size_t i=0;i<shape->count;i++)for(unsigned j=0;j<4;j++){
        minx=fmin(minx,shape->pieces[i].p[j][0]);maxx=fmax(maxx,shape->pieces[i].p[j][0]);
        minz=fmin(minz,shape->pieces[i].p[j][1]);maxz=fmax(maxz,shape->pieces[i].p[j][1]);
    }
    for(size_t i=0;i<s->count;i++){
        const Surface *t=&s->surfaces[i];
        if(t->maxx<minx||t->minx>maxx||t->maxz<minz||t->minz>maxz)continue;
        if(!reference_silhouette_receive(shape,t->p,ceiling-1,2,opacity,out,capacity,&used))return 0;
    }
    *count=used;return 1;
}
