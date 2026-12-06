/* Ported from the existing G-Police C055 mod, mod/src/strafe/.
 * Only host integration changed; motion/visual formulas retain their provenance. */
/* C055: separate render copies. Aircraft transform, bank, velocity, collision
 * hull and weapon aim remain native. The displayed hull may lean by up to the
 * configured strafe angle while the collision hull retains native orientation.
 * All bridges preserve integer flags/registers and the complete x87 state. */
#include <stdint.h>
#include <string.h>
#include <limits.h>
#include "controls_strafe_reference.h"
unsigned gp_strafe_visual_index(int angle) {return (((unsigned)(uint16_t)angle+8u)>>4)&4095u;}
static int32_t clamp32(int64_t x) {return x<INT32_MIN?INT32_MIN:x>INT32_MAX?INT32_MAX:(int32_t)x;}
static int16_t clamp16(int64_t x) {return x<INT16_MIN?INT16_MIN:x>INT16_MAX?INT16_MAX:(int16_t)x;}
static int64_t rounded(int64_t x,unsigned bits) {
    int64_t half=(int64_t)1<<(bits-1),scale=(int64_t)1<<bits;
    return x<0?-((-x+half)/scale):(x+half)/scale;
}
/* Native 47b864 defines positive bank as R'=cR+sU, U'=-sR+cU.
 * Zero input is a byte-exact copy, including existing native quantization. */
void gp_strafe_visual_roll(const int16_t source[9],int16_t output[9],int sine,int cosine) {
    int16_t value[9];memcpy(value,source,sizeof value);
    if(!sine && cosine==16384) {memcpy(output,value,sizeof value);return;}
    for(unsigned i=0;i<3;++i) {
        output[i]=clamp16(rounded((int64_t)value[i]*cosine+(int64_t)value[3+i]*sine,14));
        output[3+i]=clamp16(rounded(-(int64_t)value[i]*sine+(int64_t)value[3+i]*cosine,14));
        output[6+i]=value[6+i];
    }
}
/* Apply the same world-space rotation to an attached model direction or an
 * offset from the player origin. Rotation about the player's forward vector
 * keeps every attachment coherent with the rolled parent render copy. */
void gp_strafe_visual_rotate(const int16_t basis[9],const int32_t vector[3],int32_t output[3],int sine,int cosine) {
    int64_t right=0,up=0;
    int32_t value[3];memcpy(value,vector,sizeof value);
    if(!sine && cosine==16384) {memcpy(output,value,sizeof value);return;}
    for(unsigned i=0;i<3;++i) {right+=(int64_t)value[i]*basis[i];up+=(int64_t)value[i]*basis[3+i];}
    /* Q14 projections -> Q14 rotated differences; two more Q14 factors below.
       Reduce after each multiplication so even full-range coordinates fit. */
    int64_t dr=rounded((cosine-16384)*right-(int64_t)sine*up,14);
    int64_t du=rounded((int64_t)sine*right+(cosine-16384)*up,14);
    for(unsigned i=0;i<3;++i)
        output[i]=clamp32((int64_t)value[i]+rounded(dr*basis[i]+du*basis[3+i],28));
}
/* Only an applied visual response owns restoration. Native cockpit updates
 * during idle, disabled controls or detached view must survive unchanged. */
void gp_strafe_visual_response_begin(uint16_t *response,unsigned *saved,int angle) {
    *saved=0;
    if(!angle) return;
    *saved=0x10000u|*response;
    *response=(uint16_t)((int16_t)*response-angle/8);
}
void gp_strafe_visual_response_end(uint16_t *response,unsigned saved) {
    if(saved&0x10000u) *response=(uint16_t)saved;
}
