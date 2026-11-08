#include "engine_texture_slot.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void put(uint8_t *p,uint32_t x){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(x>>(i*8));}
int main(void){
    gp_engine_texture_record records[4]={0};gp_engine_texture_slot slots[3]={0};
    gp_engine_texture_slot_link link={0xdeadbeef,0,0,0};
    put(records[1].bytes,0x600000);records[1].bytes[4]=0x30;
    put(records[1].bytes+0x44,0);put(slots[0].bytes+8,0xabc123);
    assert(gp_engine_texture_slot_resolve(records,4,1,1,0x600000,slots,3,1,&link));
    assert(link.owner_handle==0x600000 && link.registration_index==1 &&
           link.slot_index==0 && link.device_token==0xabc123);
    assert(!gp_engine_texture_slot_resolve(records,4,1,1,0x600000,slots,3,0,&link));
    assert(!gp_engine_texture_slot_resolve(records,4,1,1,0x600004,slots,3,1,&link));
    assert(!gp_engine_texture_slot_resolve(records,4,1,0,0x600000,slots,3,1,&link));
    assert(!gp_engine_texture_slot_resolve(records,4,1,2,0x600000,slots,3,1,&link));
    assert(link.device_token==0xabc123);
    records[1].bytes[4]=0x10;
    assert(!gp_engine_texture_slot_resolve(records,4,1,1,0x600000,slots,3,1,&link));
    records[1].bytes[4]=0x30;put(records[1].bytes+0x44,2);
    put(slots[2].bytes+8,0x789456);
    assert(gp_engine_texture_slot_resolve(records,4,1,1,0x600000,slots,3,1,&link));
    assert(link.slot_index==2 && link.device_token==0x789456);
    put(records[1].bytes+0x44,3);
    assert(!gp_engine_texture_slot_resolve(records,4,1,1,0x600000,slots,3,1,&link));
    puts("Texture slot link cases passed");return 0;
}
