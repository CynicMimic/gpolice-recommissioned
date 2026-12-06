#include "host.h"
#include "win32hle.h"
#include <assert.h>
#include <string.h>

const recomp_dispatch_entry_t recomp_dispatch_table[] = {{0, NULL}};
const uint32_t recomp_dispatch_count = 0;
static uint32_t call(uint32_t *args) {
    return hle_call_guest(hle_resolve("RegEnumValueA"), 8, args);
}
int main(void) {
    recomp_host_init();
    uint32_t root=0x80000002u, b=hle_va(hle_alloc(128));
    hle_reg_set_string(root,"","Sample","value");
    uint32_t a[]={root,0,b,b+32,0,b+36,b+48,b+40};
    MEM32(b+32)=32; MEM32(b+40)=32;
    assert(call(a)==0);
    assert(MEM32(b+32)==6 && MEM32(b+40)==6 && MEM32(b+36)==1);
    assert(!strcmp(hle_ptr(b),"Sample") && !strcmp(hle_ptr(b+48),"value"));
    /* A short destination must not overwrite its sentinel. */
    MEM32(b+32)=32; MEM32(b+40)=2; MEM32(b+48)=0xdeadbeef;
    assert(call(a)==234 && MEM32(b+40)==6 && MEM32(b+48)==0xdeadbeef);
    MEM32(b+32)=6; MEM32(b+40)=32; MEM32(b)=0xdeadbeef;
    assert(call(a)==234 && MEM32(b)==0xdeadbeef);
    /* Size query and end of enumeration. */
    MEM32(b+32)=32; a[6]=0; MEM32(b+40)=0;
    assert(call(a)==0 && MEM32(b+40)==6);
    a[1]=1; assert(call(a)==259);
    a[0]=0; assert(call(a)==6);
    a[0]=root; a[3]=0; assert(call(a)==87);
    return 0;
}
