/* C042/C043 camera math, ported from the preserved restoration source.
 * Camera rows are right/up/forward in signed Q14; world Y is up. */
#ifndef GP_CAMERA_TOOLS_MATH_H
#define GP_CAMERA_TOOLS_MATH_H
#include <math.h>
#include <stdint.h>
typedef struct { double position[3], yaw, pitch; } GPCameraPose;
static inline double gp_camera_clamp(double v,double lo,double hi) {return v<lo?lo:v>hi?hi:v;}
static inline void gp_camera_seed(GPCameraPose *p,const int32_t position[3],const int16_t matrix[9]) {
    for(unsigned i=0;i<3;++i)p->position[i]=position[i];
    p->yaw=atan2(matrix[6],matrix[8]);p->pitch=atan2(-matrix[7],hypot(matrix[6],matrix[8]));
}
static inline void gp_camera_matrix(const GPCameraPose *p,int16_t m[9]) {
    double sy=sin(p->yaw),cy=cos(p->yaw),sp=sin(p->pitch),cp=cos(p->pitch);
    double a[9]={cy,0,-sy,sy*sp,cp,cy*sp,sy*cp,-sp,cy*cp};
    for(unsigned i=0;i<9;++i)m[i]=(int16_t)lround(a[i]*16384.0);
}
static inline void gp_camera_step(GPCameraPose *p,int dx,int dy,double sensitivity,
                                  int right,int forward,int up,double distance) {
    const double rad=0.0026179938779914944; /* 0.15 degrees/count at100%. */
    p->yaw=remainder(p->yaw+dx*sensitivity*rad,6.283185307179586);
    p->pitch=gp_camera_clamp(p->pitch+dy*sensitivity*rad,-1.5533430342749532,1.5533430342749532);
    double sy=sin(p->yaw),cy=cos(p->yaw),sp=sin(p->pitch),cp=cos(p->pitch);
    double v[3]={right*cy+forward*sy*cp,up-forward*sp,-right*sy+forward*cy*cp};
    double n=sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
    if(n>0)for(unsigned i=0;i<3;++i)p->position[i]=gp_camera_clamp(p->position[i]+v[i]*distance/n,-16777216.0,16777216.0);
}
/* C047 exact fixed-point table. Camera focal is an unsigned16-compatible field. */
static inline unsigned gp_camera_focal(unsigned width,unsigned slot) {
    static const unsigned cot_half_q20[]={11985279,5946770,3913339,2880939,
        2248678,1816187,1497522,1249644,1048576,879860,734221,605396};
    if(slot>=12||width<640||width>8192)return 0;
    unsigned v=(unsigned)(((uint64_t)width*cot_half_q20[slot]+(1u<<20))/(2u<<20));
    return v&&v<=30000?v:0;
}
#endif
