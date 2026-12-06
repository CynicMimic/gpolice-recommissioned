/* Historical C055/OEM reference checks, independent of the active PAL slide. */
#ifndef GP_STRAFE_SPEED_BUDGET_H
#define GP_STRAFE_SPEED_BUDGET_H
#include <stdint.h>
#include <string.h>
/* OEM target before native velocity acceleration limits. branch0=44228c,
   branch1=443a68. pitch: signed16 at5095b6; demand: signed16 player+17b;
   mode: byte+180 (1forward,2reverse,3hover); state: byte+17f.
   Keep IDIV truncation toward zero and the original operation order. */
static inline int32_t gp_strafe_speed_target(unsigned branch,int16_t pitch,
        int16_t demand,unsigned mode,unsigned state) {
    if(branch>1 || (mode!=1 && mode!=2)) return 0;
    int32_t p=pitch,d=demand;
    int32_t forward=(branch?11250:7875)+p*(branch?7500:5250)/32000;
    int32_t reverse=-(branch?6125:3500)+p*(branch?1750:1000)/32000;
    if(mode==1) return state==3?forward+4000:
        forward-((200-d)*forward)/100;
    return state==6?reverse-2000:((-100-d)*reverse)/100;
}
#endif
#ifndef GP_STRAFE_VISUAL_H
#define GP_STRAFE_VISUAL_H
#include <stdint.h>
unsigned gp_strafe_visual_index(int angle);
void gp_strafe_visual_response_begin(uint16_t *response,unsigned *saved,int angle);
void gp_strafe_visual_response_end(uint16_t *response,unsigned saved);
/* Pure Q14 operations used by the native table-driven render adapters. */
void gp_strafe_visual_roll(const int16_t source[9],int16_t output[9],int sine,int cosine);
void gp_strafe_visual_rotate(const int16_t basis[9],const int32_t vector[3],int32_t output[3],int sine,int cosine);
#endif
