#include "win32hle.h"
#include "bench_input.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>

static uint32_t read_le(FILE *f, unsigned n) {
    uint32_t v=0;
    for(unsigned i=0;i<n;i++){int c=fgetc(f); if(c==EOF) hle_fatal("Truncated state file"); v|=(uint32_t)c<<(8*i);}
    return v;
}
uint32_t gp_load_snapshot(const char *path) {
    FILE *f=fopen(path,"rb");
    if(!f) {perror(path); return 0;}
    char magic[8];
    if(fread(magic,1,8,f)!=8 || memcmp(magic,"GPNAT001",8)) hle_fatal("Invalid state format");
    uint32_t base=read_le(f,4),size=read_le(f,4),entry=read_le(f,4);
    uint32_t rr=read_le(f,4),rs=read_le(f,4),n=read_le(f,4);
    if(base!=0x400000 || size!=0x445000 || entry!=0x4beb4c || rr>size || rs>size-rr || n!=144)
        hle_fatal("Unexpected OEM image layout");
    if(hle_vm_reserve(base,size)!=base) hle_fatal("Cannot reserve guest state");
    if(fread(hle_ptr(base),1,size,f)!=size) hle_fatal("Truncated guest state");
    /* Reject the earlier invalid extraction even when launched directly. The
     * original OEM BSS must be zero before its CRT initializers run. */
    for(uint32_t rva=0x12c000;rva<0x403600;rva++)
        if(MEM8(base+rva)) hle_fatal("Invalid nonzero OEM BSS; regenerate prepared state");
    hle_module_add("C:\\gpolice.exe",base,rr,rs,1);
    /* The prepared OEM image is never released. Pin it so checked native
     * reads of its static data skip the reservation lock (hle_vm_pin). */
    hle_vm_pin(base,size);
    for(uint32_t i=0;i<n;i++) {
        uint32_t va=read_le(f,4),len=read_le(f,2);char name[256];
        if(va<base || va>base+size-4 || !len || len>=sizeof name) hle_fatal("Invalid import record");
        if(fread(name,1,len,f)!=len) hle_fatal("Truncated import"); name[len]=0;
        if (!hle_resolve(name)) fprintf(stderr,"[gpolice] Missing import: %s\n",name);
        /* Unknown-shim diagnostics retain the string for the process lifetime.
         * A benchmark clock may replace timeGetTime (GP_BENCH_STEP_MS). */
        uint32_t bench=gp_bench_import(name);
        MEM32(va)=bench?bench:hle_resolve_or_stub(strdup(name));
    }
    if(fgetc(f)!=EOF) hle_fatal("Unexpected trailing state bytes");
    fclose(f);
    fprintf(stderr,"[gpolice] Prepared data loaded; %u imports, no PE execution\n",n);
    return entry;
}
