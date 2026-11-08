#ifndef GP_HAZE_MODEL_H
#define GP_HAZE_MODEL_H
#include <math.h>
#include <stdint.h>
/* Raw OEM world units; positive Y is altitude. Linear density rising to a fixed
 * world height has an analytic integral, including horizontal rays. Above that
 * height density stays at its maximum; it is not a finite top boundary. */
typedef struct {
    float colour[3],camera_y,inverse[9];
    float origin_x,origin_y,focal_x,focal_y,near_depth,far_depth;
    float ceiling,density;
    uint32_t region;
    /* Base is raw world Y. Fade endpoints are camera-projected distance
     * (decoded native depth * 16), before inverse projection. They include
     * FOV/aspect scaling; zero-initialized generic profiles are unbounded. */
    float base_height,fade_start,fade_end;
    /* Radial profiles use raw world radii, with camera minus player as origin.
     * Zero retains the projected-depth fixture/legacy contract. */
    int radial;
    float camera_from_player[3];
} gp_haze_frame;
/* Conservative screen bounds of rays that can reach the elevated layer
 * before the current horizon. Used only to skip provably clear air. */
static inline int gp_haze_screen_bounds(const gp_haze_frame *f,float w,float h,float out[4]){
    out[0]=out[1]=0;out[2]=w;out[3]=h;
    /* Radial distance also fades clear air. Its replay needs the whole view. */
    if(f->radial||f->camera_y>=f->base_height||f->fade_end<=0)return 1;
    float p[4][3]={{0,0,0},{w,0,0},{w,h,0},{0,h,0}},q[8][2];int count=0;
    for(int i=0;i<4;i++)p[i][2]=f->camera_y-f->base_height+f->fade_end*(
        f->inverse[1]*(p[i][0]-f->origin_x)*2/f->focal_x+
        f->inverse[4]*(f->origin_y-p[i][1])*2/f->focal_y+f->inverse[7]);
    for(int i=0;i<4;i++){
        float *a=p[i],*b=p[(i+1)%4];
        if(a[2]>=0){q[count][0]=a[0];q[count++][1]=a[1];}
        if((a[2]<0)!=(b[2]<0)){float t=a[2]/(a[2]-b[2]);q[count][0]=a[0]+t*(b[0]-a[0]);q[count++][1]=a[1]+t*(b[1]-a[1]);}
    }
    if(!count)return 0;
    out[0]=out[2]=q[0][0];out[1]=out[3]=q[0][1];
    for(int i=1;i<count;i++){out[0]=fminf(out[0],q[i][0]);out[1]=fminf(out[1],q[i][1]);out[2]=fmaxf(out[2],q[i][0]);out[3]=fmaxf(out[3],q[i][1]);}
    return 1;
}
static inline double gp_haze_primitive(double y,double h){
    return y<=0?0:y>=h?y-h*.5:y*y/(2*h);
}
static inline double gp_haze_transmittance(double y,double dy,double distance,double ceiling,double density){
    double mean=fabs(dy)<.01?fmax(0,fmin(1,y/ceiling)):
        (gp_haze_primitive(y+dy,ceiling)-gp_haze_primitive(y,ceiling))/dy;
    return exp(-fmax(0,fmin(1,mean))*fmax(0,distance)*density);
}
#endif
