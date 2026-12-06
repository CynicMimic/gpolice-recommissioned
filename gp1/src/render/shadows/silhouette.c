#include "silhouette.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {double left,right;unsigned le,re;} Interval;
static int compare_double(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
static int compare_interval(const void *a,const void *b){return compare_double(&((const Interval*)a)->left,&((const Interval*)b)->left);}
static double at(const GPShadowEdge *e,double z){return e->x0+(z-e->z0)*(e->x1-e->x0)/(e->z1-e->z0);}
static int same_line(const GPShadowEdge *a,const GPShadowEdge *b,double z0,double z1){
    return fabs(at(a,z0)-at(b,z0))<1e-6&&fabs(at(a,z1)-at(b,z1))<1e-6;
}
static int level(GPShadowSilhouette *s,size_t *n,double z){
    if(*n==GP_SILHOUETTE_LEVELS)return 0;
    s->levels[(*n)++]=z;return 1;
}
int gp_shadow_silhouette_build(GPShadowSilhouette *s,const double (*v)[3],unsigned nv,
    const uint16_t (*tri)[3],unsigned nt,const int32_t origin[3],const int16_t basis[9]){
    if(!s)return 0;
    s->count=0;
    if(!v||!tri||!origin||!basis||!nv||nv>512||!nt||nt>1024)return 0;
    double p[512][2];size_t ne=0,nl=0;
    /* Exact-bit hashing replaces the quadratic duplicate-edge search, while
     * retaining first occurrence order and the original edge representation. */
    unsigned edge_table[8192]={0};
    double edge_minx[GP_SILHOUETTE_EDGES],edge_maxx[GP_SILHOUETTE_EDGES];
    unsigned triangle_edges[1024][3];
    for(unsigned i=0;i<nv;i++){
        for(unsigned k=0;k<2;k++){
            unsigned axis=k?2:0;double x=origin[axis];
            for(unsigned j=0;j<3;j++)x+=v[i][j]*basis[j*3+axis]/16384.;
            if(!isfinite(x)||fabs(x)>0x700000)return 0;
            p[i][k]=x;
        }
        if(!level(s,&nl,p[i][1]))return 0;
    }
    for(unsigned i=0;i<nt;i++)for(unsigned j=0;j<3;j++){
        unsigned a=tri[i][j],b=tri[i][(j+1)%3];
        if(a>=nv||b>=nv)return 0;
        GPShadowEdge e={p[a][0],p[a][1],p[b][0],p[b][1]};
        if(e.z1<e.z0){double t=e.x0;e.x0=e.x1;e.x1=t;t=e.z0;e.z0=e.z1;e.z1=t;}
        /* Dedup shared edges before the intersection sweep. */
        uint64_t bits[4],hash=UINT64_C(1469598103934665603);
        memcpy(bits,&e,sizeof bits);
        for(unsigned h=0;h<4;h++){hash^=bits[h];hash*=UINT64_C(1099511628211);hash^=hash>>32;}
        unsigned slot=(unsigned)hash&8191;
        while(edge_table[slot]&&memcmp(&s->edges[edge_table[slot]-1],&e,sizeof e))slot=(slot+1)&8191;
        size_t k=edge_table[slot]?edge_table[slot]-1:ne;
        if(k==ne)edge_table[slot]=(unsigned)ne+1;
        if(k==ne){
            if(ne==GP_SILHOUETTE_EDGES)return 0;
            edge_minx[ne]=e.x0<e.x1?e.x0:e.x1;
            edge_maxx[ne]=e.x0>e.x1?e.x0:e.x1;
            s->edges[ne++]=e;
        }
        triangle_edges[i][j]=(unsigned)k;
    }
    /* A union boundary can change only at a vertex or edge crossing. */
    for(size_t i=0;i<ne;i++)for(size_t j=i+1;j<ne;j++){
        const GPShadowEdge *a=&s->edges[i],*b=&s->edges[j];
        if(a->z0>=b->z1||b->z0>=a->z1||
           edge_maxx[i]<edge_minx[j]||edge_maxx[j]<edge_minx[i])continue;
        double low=fmax(a->z0,b->z0),high=fmin(a->z1,b->z1);
        if(high-low<1e-8)continue;
        double d0=at(a,low)-at(b,low),d1=at(a,high)-at(b,high);
        if((d0<0&&d1>0)||(d0>0&&d1<0))
            if(!level(s,&nl,low+(high-low)*d0/(d0-d1)))return 0;
    }
    qsort(s->levels,nl,sizeof *s->levels,compare_double);
    size_t unique=0;
    for(size_t i=0;i<nl;i++)if(!unique||s->levels[i]-s->levels[unique-1]>1e-7)
        s->levels[unique++]=s->levels[i];
    /* Carry exact boundary lines across irrelevant internal crossings. */
    unsigned previous[1024],previous_le[1024],previous_re[1024];size_t np=0;
    for(size_t band=1;band<unique;band++){
        double z0=s->levels[band-1],z1=s->levels[band],z=(z0+z1)*.5;
        Interval intervals[1024];size_t ni=0;
        for(unsigned i=0;i<nt;i++){
            Interval in={.left=INFINITY,.right=-INFINITY};unsigned hits=0;
            for(unsigned j=0;j<3;j++){
                unsigned ei=triangle_edges[i][j];const GPShadowEdge *e=&s->edges[ei];
                if(z<=e->z0||z>=e->z1)continue;
                double x=at(e,z);hits++;
                if(x<in.left){in.left=x;in.le=ei;}
                if(x>in.right){in.right=x;in.re=ei;}
            }
            if(hits>=2&&in.right-in.left>1e-8)intervals[ni++]=in;
        }
        qsort(intervals,ni,sizeof *intervals,compare_interval);
        size_t merged=0;
        for(size_t i=0;i<ni;i++){
            if(merged&&intervals[i].left<=intervals[merged-1].right+1e-7){
                if(intervals[i].right>intervals[merged-1].right){
                    intervals[merged-1].right=intervals[i].right;
                    intervals[merged-1].re=intervals[i].re;
                }
            }else intervals[merged++]=intervals[i];
        }
        unsigned next[1024],next_le[1024],next_re[1024];
        for(size_t i=0;i<merged;i++){
            Interval *in=&intervals[i];size_t found=s->count;
            for(size_t j=0;j<np;j++)if(
                same_line(&s->edges[in->le],&s->edges[previous_le[j]],z0,z1)&&
                same_line(&s->edges[in->re],&s->edges[previous_re[j]],z0,z1)){
                found=previous[j];break;
            }
            if(found==s->count){
                if(s->count==GP_SILHOUETTE_PIECES){s->count=0;return 0;}
                s->count++;
                s->pieces[found]=(GPShadowTrapezoid){{
                    {at(&s->edges[in->le],z0),z0},{at(&s->edges[in->re],z0),z0},
                    {0,0},{0,0}}};
            }
            s->pieces[found].p[2][0]=at(&s->edges[in->re],z1);
            s->pieces[found].p[2][1]=z1;
            s->pieces[found].p[3][0]=at(&s->edges[in->le],z1);
            s->pieces[found].p[3][1]=z1;
            next[i]=(unsigned)found;next_le[i]=in->le;next_re[i]=in->re;
        }
        np=merged;memcpy(previous,next,np*sizeof *next);
        memcpy(previous_le,next_le,np*sizeof *next_le);memcpy(previous_re,next_re,np*sizeof *next_re);
    }
    return 1;
}
/* Half-plane clipping keeps continuous world coordinates until final output. */
typedef struct {double p[3];} Point;
static unsigned clip(const Point *in,unsigned n,Point *out,double x,double y,double z,double d){
    unsigned used=0;
    for(unsigned i=0;i<n;i++){
        const Point *a=&in[i],*b=&in[(i+1)%n];
        double da=x*a->p[0]+y*a->p[1]+z*a->p[2]+d,db=x*b->p[0]+y*b->p[1]+z*b->p[2]+d;
        int ia=da>=0,ib=db>=0;
        if(ia)out[used++]=*a;
        if(ia!=ib){double t=da/(da-db);for(unsigned k=0;k<3;k++)out[used].p[k]=a->p[k]+t*(b->p[k]-a->p[k]);used++;}
    }
    return used;
}
int gp_shadow_silhouette_receive(const GPShadowSilhouette *s,const double r[3][3],
    double ceiling,double lift,unsigned opacity,GPShadowReceiverTriangle *out,size_t capacity,size_t *count){
    if(!s||!r||!out||!count||*count>capacity||opacity>255||s->count>GP_SILHOUETTE_PIECES)return 0;
    if(!opacity)return 1;
    double minx=fmin(r[0][0],fmin(r[1][0],r[2][0])),maxx=fmax(r[0][0],fmax(r[1][0],r[2][0]));
    double minz=fmin(r[0][2],fmin(r[1][2],r[2][2])),maxz=fmax(r[0][2],fmax(r[1][2],r[2][2]));
    for(size_t i=0;i<s->count;i++){
        const GPShadowTrapezoid *t=&s->pieces[i];
        double left=fmin(t->p[0][0],t->p[3][0]),right=fmax(t->p[1][0],t->p[2][0]);
        if(maxx<left||minx>right||maxz<t->p[0][1]||minz>t->p[2][1])continue;
        Point a[12],b[12];for(unsigned j=0;j<3;j++)memcpy(a[j].p,r[j],sizeof a[j].p);
        unsigned n=3;
        for(unsigned j=0;j<4&&n>=3;j++){
            const double *p=t->p[j],*q=t->p[(j+1)%4];
            double dx=q[0]-p[0],dz=q[1]-p[1];
            if(fabs(dx)+fabs(dz)<1e-10)continue;
            n=clip(a,n,b,-dz,0,dx,dz*p[0]-dx*p[1]);memcpy(a,b,n*sizeof *a);
        }
        if(isfinite(ceiling)){n=clip(a,n,b,0,-1,0,ceiling);memcpy(a,b,n*sizeof *a);}
        for(unsigned j=1;j+1<n;j++){
            double area=(a[j].p[0]-a[0].p[0])*(a[j+1].p[2]-a[0].p[2])-
                (a[j].p[2]-a[0].p[2])*(a[j+1].p[0]-a[0].p[0]);
            if(fabs(area)<1e-5)continue;
            if(*count==capacity)return 0;
            GPShadowReceiverTriangle *o=&out[(*count)++];const unsigned idx[]={0,j,j+1};
            for(unsigned k=0;k<3;k++){
                for(unsigned axis=0;axis<3;axis++)o->v[k].xyz[axis]=(int32_t)lround(a[idx[k]].p[axis]+(axis==1?lift:0));
                o->v[k].alpha=(uint8_t)opacity;
            }
        }
    }
    return 1;
}
