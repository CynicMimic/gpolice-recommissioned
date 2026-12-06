#include "engine_texture_slot.h"

static uint32_t word(const uint8_t *p){
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}

int gp_engine_texture_slot_resolve(const gp_engine_texture_record *records,
    size_t record_capacity,uint32_t last_registration_index,
    uint32_t registration_index,uint32_t expected_owner_handle,
    const gp_engine_texture_slot *slots,size_t slot_capacity,
    int upload_committed,gp_engine_texture_slot_link *out){
    if(!records || !slots || !out || !expected_owner_handle ||
       !upload_committed || !registration_index ||
       registration_index>last_registration_index ||
       registration_index>=record_capacity)return 0;
    const uint8_t *r=records[registration_index].bytes;
    if(word(r)!=expected_owner_handle || (r[4]&0x30)!=0x30)return 0;
    uint32_t slot_index=word(r+0x44);
    if(slot_index>=slot_capacity)return 0;
    gp_engine_texture_slot_link link={expected_owner_handle,registration_index,
        slot_index,word(slots[slot_index].bytes+8)};
    *out=link;
    return 1;
}
