#include "mask.h"
#include "project.h"
#include <math.h>
#include <string.h>
#include <limits.h>
#include <stdlib.h>

#define RASTER_SIDE 129
#define RASTER_COUNT (RASTER_SIDE*RASTER_SIDE)
static int32_t floor_cell(int32_t v) {
    int64_t n=v;
    if(n<0) n-=GP_SHADOW_MASK_STEP-1;
    return (int32_t)(n/GP_SHADOW_MASK_STEP*GP_SHADOW_MASK_STEP);
}
static double edge(double ax,double az,double bx,double bz,double x,double z) {
    return (bx-ax)*(z-az)-(bz-az)*(x-ax);
}
static int build(const double (*v)[3],unsigned nv,
                         const uint16_t (*t)[3],unsigned nt,
                         const int32_t origin[3],const int16_t basis[9],
                         GPShadowMask *out,int half_soft) {
    /* X / -Z plane basis gives the existing, independently tested projection
     * helper an exact vertical projection. Its local Y is negated below. */
    static const int16_t flat[9]={16384,0,0,0,0,-16384,0,16384,0};
    static const int32_t zero[3]={0,0,0};
    static const unsigned wide[9]={1,8,28,56,70,56,28,8,1};
    static const unsigned narrow[9]={0,0,0,64,128,64,0,0,0};
    /* Binomial variance 2 -> 0.5: exactly half the blur standard deviation.
     * Both kernels sum to 256, preserving normalization and opaque centre. */
    const unsigned *kernel=half_soft?narrow:wide;
    int16_t xy[GP_SHADOW_MAX_VERTICES][2];
    uint8_t raw[RASTER_COUNT];
    uint16_t horizontal[RASTER_COUNT];
    GPShadowMask result;
    int32_t relative[3];
    if(!v || !t || !origin || !basis || !out || !nv || nv>GP_SHADOW_MAX_VERTICES
       || !nt || nt>1024 || origin[0]<INT32_MIN+16384 || origin[0]>INT32_MAX-16384
       || origin[2]<INT32_MIN+16384 || origin[2]>INT32_MAX-16384) return 0;
    int32_t cx=floor_cell(origin[0]),cz=floor_cell(origin[2]);
    memset(&result,0,sizeof result);
    result.x=cx-8192;result.z=cz-8192;result.active=0;
    relative[0]=origin[0]-cx;relative[1]=8192;relative[2]=origin[2]-cz;
    if(!gp_shadow_project(v,nv,relative,basis,zero,flat,xy)) return 0;
    for(unsigned i=0;i<nv;++i) {
        /* Leave a full kernel margin rather than silently crop an unsupported
         * future craft. Current Havoc/Venom fit at every root orientation. */
        if(abs((int)xy[i][0])>7680 || abs((int)xy[i][1])>7680) return 0;
    }
    memset(raw,0,sizeof raw);
    for(unsigned f=0;f<nt;++f) {
        if(t[f][0]>=nv || t[f][1]>=nv || t[f][2]>=nv) return 0;
        double x[3],z[3];
        for(unsigned j=0;j<3;++j) {
            x[j]=((double)xy[t[f][j]][0]+8192)/128;
            z[j]=(-(double)xy[t[f][j]][1]+8192)/128;
        }
        double area=edge(x[0],z[0],x[1],z[1],x[2],z[2]);
        if(fabs(area)<1e-12) continue;
        int x0=(int)ceil(fmin(x[0],fmin(x[1],x[2])));
        int x1=(int)floor(fmax(x[0],fmax(x[1],x[2])));
        int z0=(int)ceil(fmin(z[0],fmin(z[1],z[2])));
        int z1=(int)floor(fmax(z[0],fmax(z[1],z[2])));
        if(x0<0)x0=0;
        if(x1>=RASTER_SIDE)x1=RASTER_SIDE-1;
        if(z0<0)z0=0;
        if(z1>=RASTER_SIDE)z1=RASTER_SIDE-1;
        double sign=area>0?1:-1;
        for(int iz=z0;iz<=z1;++iz) for(int ix=x0;ix<=x1;++ix) {
            if(raw[iz*RASTER_SIDE+ix])continue;
            if(sign*edge(x[0],z[0],x[1],z[1],ix,iz)>=0 &&
               sign*edge(x[1],z[1],x[2],z[2],ix,iz)>=0 &&
               sign*edge(x[2],z[2],x[0],z[0],ix,iz)>=0)
                raw[iz*RASTER_SIDE+ix]=255;
        }
    }
    for(int iz=0;iz<RASTER_SIDE;++iz) for(int ix=0;ix<RASTER_SIDE;++ix) {
        unsigned sum=0;
        for(int k=-4;k<=4;++k)if(ix+k>=0 && ix+k<RASTER_SIDE)
            sum+=kernel[k+4]*raw[iz*RASTER_SIDE+ix+k];
        horizontal[iz*RASTER_SIDE+ix]=(uint16_t)sum;
    }
    for(unsigned iz=0;iz<GP_SHADOW_MASK_SIDE;++iz)for(unsigned ix=0;ix<GP_SHADOW_MASK_SIDE;++ix) {
        unsigned sum=0;
        for(int k=-4;k<=4;++k)if((int)(iz*2)+k>=0 && (int)(iz*2)+k<RASTER_SIDE)
            sum+=kernel[k+4]*horizontal[((int)(iz*2)+k)*RASTER_SIDE+ix*2];
        uint8_t a=(uint8_t)((sum+32768u)/65536u);
        result.alpha[iz*GP_SHADOW_MASK_SIDE+ix]=a;
        if(a)++result.active;
    }
    if(!result.active)return 0;
    *out=result;
    return 1;
}

int gp_shadow_mask_build(const double (*v)[3],unsigned nv,const uint16_t (*t)[3],unsigned nt,
    const int32_t origin[3],const int16_t basis[9],GPShadowMask *out){
    return build(v,nv,t,nt,origin,basis,out,0);
}
int gp_shadow_mask_build_half_soft(const double (*v)[3],unsigned nv,const uint16_t (*t)[3],unsigned nt,
    const int32_t origin[3],const int16_t basis[9],GPShadowMask *out){
    return build(v,nv,t,nt,origin,basis,out,1);
}
