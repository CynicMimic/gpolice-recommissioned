#include "shadows/silhouette.h"
#include "shadows/models.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static double area(const GPShadowSilhouette *s){
    double a=0;for(size_t i=0;i<s->count;i++)for(unsigned j=0;j<4;j++){
        const double *p=s->pieces[i].p[j],*q=s->pieces[i].p[(j+1)%4];a+=(p[0]*q[1]-q[0]*p[1])/2;
    }return a;
}
static int triangle_contains(const double p[3][2],double x,double z){
    int positive=0,negative=0;
    for(unsigned i=0;i<3;i++){
        unsigned j=(i+1)%3;double e=(p[j][0]-p[i][0])*(z-p[i][1])-(p[j][1]-p[i][1])*(x-p[i][0]);
        positive|=e>1e-7;negative|=e< -1e-7;
    }
    double a=(p[1][0]-p[0][0])*(p[2][1]-p[0][1])-(p[1][1]-p[0][1])*(p[2][0]-p[0][0]);
    return fabs(a)>1e-7&&!(positive&&negative);
}
static unsigned contains(const GPShadowSilhouette *s,double x,double z){
    unsigned n=0;
    for(size_t i=0;i<s->count;i++){
        const GPShadowTrapezoid *t=&s->pieces[i];
        if(z<=t->p[0][1]||z>=t->p[2][1])continue;
        double u=(z-t->p[0][1])/(t->p[2][1]-t->p[0][1]);
        double l=t->p[0][0]+u*(t->p[3][0]-t->p[0][0]),r=t->p[1][0]+u*(t->p[2][0]-t->p[1][0]);
        if(x>l&&x<r)n++;
    }return n;
}
int main(void){
    GPShadowSilhouette *s=calloc(1,sizeof *s);assert(s);
    const int32_t o[]={0,2000,0};const int16_t identity[]={16384,0,0,0,16384,0,0,0,16384};
    /* Overlap, duplicate faces and reversed winding still form one union. */
    const double v[][3]={{0,0,0},{100,0,0},{0,0,100},{100,0,100}};
    const uint16_t t[][3]={{0,1,2},{1,2,3},{2,1,0}};
    assert(gp_shadow_silhouette_build(s,v,4,t,3,o,identity));
    assert(s->count==1&&fabs(area(s)-10000)<1e-6);
    /* Crossing edges create a new sweep level, not a coarse grid step. */
    const double cross[][3]={{0,0,0},{200,0,0},{100,0,200},{0,0,200},{200,0,200},{100,0,0}};
    const uint16_t ct[][3]={{0,1,2},{3,4,5}};
    assert(gp_shadow_silhouette_build(s,cross,6,ct,2,o,identity));
    assert(fabs(area(s)-30000)<1e-6);
    for(unsigned craft=0;craft<2;craft++)for(unsigned angle=0;angle<4;angle++){
        const GPShadowSource *src=craft?&venom_source:&havoc_source;
        double yaw=angle*.63,pitch=angle*.21,cy=cos(yaw),sy=sin(yaw),cp=cos(pitch),sp=sin(pitch);
        int16_t b[9]={(int16_t)lround(cy*16384),0,(int16_t)lround(sy*16384),
            (int16_t)lround(sy*sp*16384),(int16_t)lround(cp*16384),(int16_t)lround(-cy*sp*16384),
            (int16_t)lround(-sy*cp*16384),(int16_t)lround(sp*16384),(int16_t)lround(cy*cp*16384)};
        assert(gp_shadow_silhouette_build(s,src->v,src->nv,src->t,src->nt,o,b));
        assert(s->count>0&&s->count<GP_SILHOUETTE_PIECES);
        double projected[512][2];
        for(unsigned i=0;i<src->nv;i++)for(unsigned k=0;k<2;k++){
            projected[i][k]=0;for(unsigned j=0;j<3;j++)projected[i][k]+=src->v[i][j]*b[j*3+(k?2:0)]/16384.;
        }
        /* Independently compare exact source triangle coverage and disjoint
         * union pieces at off-grid points in both craft and several poses. */
        for(int z=-7500;z<7500;z+=137)for(int x=-7500;x<7500;x+=163){
            double px=x+.37,pz=z+.19;int expected=0;
            for(unsigned i=0;i<src->nt&&!expected;i++){
                double q[3][2];for(unsigned j=0;j<3;j++)for(unsigned k=0;k<2;k++)q[j][k]=projected[src->t[i][j]][k];
                expected=triangle_contains(q,px,pz);
            }
            unsigned actual=contains(s,px,pz);assert(actual<=1);assert(!!actual==expected);
        }
        printf("craft=%u pose=%u exact silhouette pieces=%zu\n",craft,angle,s->count);
    }
    GPShadowReceiverTriangle output[4096];size_t count=0;
    const double receiver[3][3]={{-8000,-48000,-8000},{8000,48000,-8000},{0,0,8000}};
    assert(gp_shadow_silhouette_receive(s,receiver,1000,2,250,output,4096,&count)&&count>0);
    for(size_t i=0;i<count;i++)for(unsigned j=0;j<3;j++){
        assert(output[i].v[j].alpha==250&&output[i].v[j].xyz[1]<=1002);
        assert(abs(output[i].v[j].xyz[1]-2-6*output[i].v[j].xyz[0])<=4);
    }
    count=0;assert(!gp_shadow_silhouette_receive(s,receiver,1000,2,250,output,1,&count));
    free(s);puts("Exact nonoverlapping source silhouette, source coverage, slope and capacity passed");
}
