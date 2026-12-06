#include "host.h"
#include "win32hle.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
int main(void) {
    recomp_host_init();assert(hle_vm_reserve(0x600000,65536)==0x600000);
    assert(hle_vm_reserve(0x610000,65536)==0x610000);
    MEM32(0x600001)=0x12345678;MEM32(0x60fffc)=0xaabbccdd;
    uint32_t value=0xdeadbeef;
    assert(hle_vm_read(0x600001,&value,4)&&value==0x12345678);
    assert(hle_vm_read(0x60fffc,&value,4)&&value==0xaabbccdd);
    value=0xdeadbeef;
    assert(!hle_vm_read(0x60fffe,&value,4)&&value==0xdeadbeef); /* Separate reservations. */
    assert(!hle_vm_read(0,&value,4)&&value==0xdeadbeef);
    assert(!hle_vm_read(0xffffffff,&value,4)&&value==0xdeadbeef);
    assert(!hle_vm_read(0x600000,&value,SIZE_MAX)&&value==0xdeadbeef);
    assert(!hle_vm_read(0x600000,NULL,4));assert(hle_vm_read(0xffffffff,NULL,0));
    hle_vm_release(0x600000,65536);
    assert(!hle_vm_read(0x600001,&value,4)&&value==0xdeadbeef);
    uint32_t heap=hle_va(hle_alloc(80));memcpy(hle_ptr(heap),"native texture lease",21);
    char copy[21];assert(hle_vm_read(heap,copy,sizeof copy)&&!strcmp(copy,"native texture lease"));
    puts("checked guest copies: reserved boundaries, release, overflow, zero length and heap pass");
}
