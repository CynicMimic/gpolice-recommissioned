/* Native binding for the real recompilation resource allocator. Only the
 * canonical resource owner, CPU image allocator and verified callback installer
 * are called; no
 * legacy graphics API is involved. */
#include "win32hle.h"
#include "oem_resources.h"
#include <string.h>
static int read_memory(void *context,uint32_t address,void *out,size_t size){(void)context;return hle_vm_read(address,out,size);}
static int write_memory(void *context,uint32_t address,const void *data,size_t size){
    (void)context;uint8_t prior[256];
    if(size>sizeof prior || !hle_vm_read(address,prior,size))return 0;
    /* The resource owner and render calls share the native engine thread;
     * the checked reservation and the engine lease own this data write. */
    memcpy(hle_ptr(address),data,size);return 1;
}
static uint32_t call_engine(void *context,uint32_t entry,uint32_t argument){
    (void)context;
    if(entry!=0x47f8b8 && entry!=0x47f888 && entry!=0x493d28 && entry!=0x4aa0d7 && entry!=0x4be0ea)hle_fatal("Unexpected native engine resource/installer entry");
    uint32_t saved=g_eax;g_eax=argument;uint32_t result=hle_call_guest(entry,0,NULL);g_eax=saved;return result;
}
gp_oem_memory gp_oem_runtime_memory(void){return (gp_oem_memory){NULL,read_memory,write_memory,call_engine};}
