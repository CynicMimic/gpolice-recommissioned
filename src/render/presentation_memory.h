#ifndef GP_PRESENTATION_MEMORY_H
#define GP_PRESENTATION_MEMORY_H
#include "engine_geometry.h"
#include <stdio.h>
#include <stdlib.h>
static inline void gp_presentation_fail(const char *message){fprintf(stderr,"[native-presentation] %s\n",message);abort();}
static inline uint32_t gp_presentation_word(const gp_engine_view *v,uint32_t address) {
    uint8_t b[4];if(address>UINT32_MAX-4||!v->read(v->context,address,b,4))gp_presentation_fail("Unmapped original presentation state");
    return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
}
static inline unsigned gp_presentation_half(const gp_engine_view *v,uint32_t address) {
    uint8_t b[2];if(address>UINT32_MAX-2||!v->read(v->context,address,b,2))gp_presentation_fail("Unmapped original presentation state");
    return (unsigned)b[0]|(unsigned)b[1]<<8;
}
static inline int gp_presentation_string(const gp_engine_view *v,uint32_t address,char *out,unsigned capacity) {
    if(!address||address>UINT32_MAX-capacity)return -1;
    for(unsigned n=0;n<capacity;++n){if(!v->read(v->context,address+n,out+n,1))return -1;if(!out[n])return (int)n;}
    return -1;
}
static inline void gp_presentation_origin(const gp_engine_view *v,int *x,int *y) {
    uint32_t surface=gp_presentation_word(v,0x53e0b8);if(!surface||surface>UINT32_MAX-16)gp_presentation_fail("Invalid original presentation surface");
    uint32_t viewport=gp_presentation_word(v,surface+12);if(!viewport||viewport>UINT32_MAX-16)gp_presentation_fail("Invalid original presentation viewport");
    *x=(int16_t)gp_presentation_half(v,viewport+8);*y=(int16_t)gp_presentation_half(v,viewport+12);
}
#endif
