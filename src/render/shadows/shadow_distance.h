#ifndef GP_SHADOW_DISTANCE_H
#define GP_SHADOW_DISTANCE_H
#include <stdint.h>
#include <math.h>
/* Camera-centred world distance, independent of hull visibility. The final
 * 15% fades only when the user asks for less than the overall draw range. */
static inline uint32_t gp_shadow_distance_limit(uint32_t overall,unsigned percent){
    return overall && overall<=8388608 && percent<=100 ?
        (uint32_t)((uint64_t)overall*percent/100):0;
}
static inline double gp_shadow_distance_fade(const int32_t origin[3],
    const int32_t camera[3],uint32_t limit,int fade){
    if(!limit)return 0;
    double squared=0;
    for(unsigned j=0;j<3;j++){double d=(double)origin[j]-camera[j];squared+=d*d;}
    if(squared>(double)limit*limit)return 0;
    if(!fade||squared<=(.85*limit)*(.85*limit))return 1;
    double t=(sqrt(squared)/limit-.85)/.15;
    return fmax(0,1-t*t*(3-2*t));
}
#endif
