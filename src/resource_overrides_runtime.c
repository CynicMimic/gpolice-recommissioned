#include "win32hle.h"
#include "resource_overrides.h"
#include <string.h>
void gp_resource_overrides_loaded(uint32_t header_address,uint32_t payload_address){
    if(!gp_resource_overrides_active())return;
    uint32_t header[5];uint8_t payload[8204];
    if(!hle_vm_read(header_address,header,sizeof header)||header[4]||header[1]>sizeof payload)return;
    if(!hle_vm_read(payload_address,payload,header[1]))return;
    if(gp_resource_overrides_apply(header,payload,header[1]))
        memcpy(hle_ptr(payload_address),payload,header[1]);
}
