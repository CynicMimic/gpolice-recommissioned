#include "engine_texture_registration.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

int main(void){
    gp_engine_texture_record r[4];memset(r,0x5a,sizeof r);
    uint32_t count=0;gp_engine_texture_registration_result out;
    gp_engine_texture_registration_input in={.owner_handle=0x600000,
        .descriptor={0x80,0x02,0xe0,0x01,0,0,0x51,0x0e},.mode_flags=0x20};
    assert(gp_engine_texture_registration_apply(&in,r,4,&count,&out));
    assert(count==1 && out.index==1 && out.created);
    assert(r[0].bytes[0]==0x5a && r[1].bytes[4]==6 && r[1].bytes[5]==0x71);
    assert(r[1].bytes[20]==2 && r[1].bytes[28]==0 && r[1].bytes[29]==0 &&
           r[1].bytes[30]==0x20 && r[1].bytes[31]==0x44);
    in.descriptor[6]=0;in.descriptor[7]=0;in.mode_flags=0;in.force_flag=1;
    assert(gp_engine_texture_registration_apply(&in,r,4,&count,&out));
    assert(count==1 && out.index==1 && !out.created && r[1].bytes[4]==7 &&
           r[1].bytes[5]==0x71 && r[1].bytes[20]==2);
    in.owner_handle=0x600004;
    assert(gp_engine_texture_registration_apply(&in,r,4,&count,&out));
    assert(count==2 && out.index==2 && out.created && r[2].bytes[4]==1);
    in.owner_handle=0;assert(!gp_engine_texture_registration_apply(&in,r,4,&count,&out));
    printf("Texture registration unit cases passed\n");
    return 0;
}
