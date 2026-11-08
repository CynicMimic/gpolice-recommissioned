#include "win32hle.h"

/* The implemented HLE primarily models Win95 ANSI APIs. Advertise that to
 * Watcom's CRT instead of claiming NT and selecting missing Unicode calls. */
static void gp_GetVersion(void) { RET(0x80000000u | (950u<<16) | 4u, 0); }
static void gp_SystemParametersInfoA(void) {
    static uint32_t screensaver;
    switch(A32(0)) {
    case 0x10: if(!A32(2)) RET(0,4); MEM32(A32(2))=screensaver; RET(1,4);
    case 0x11: screensaver=A32(1)!=0; RET(1,4);
    default: hle_set_last_error(120); RET(0,4);
    }
}
static void gp_GetCommandLineW(void) {
    static uint32_t text;
    const char *s="C:\\gpolice.exe";
    if(!text) {text=hle_va(hle_alloc(64)); for(unsigned i=0;s[i];i++) MEM16(text+i*2)=(unsigned char)s[i];}
    RET(text,0);
}
static void gp_MessageBoxA(void) {
    fprintf(stderr,"[gpolice] Modal message: %s: %s\n",ASTR(2),ASTR(1));
    /* Unattended diagnostics must stop on prompts, never spin by automatically
     * choosing Retry or silently certify an error as a completed launch. */
    hle_fatal("Modal interaction required; native startup is incomplete");
}
static void gp_CharUpperBuffA(void) {
    unsigned char *p=APTR(0); uint32_t n=A32(1);
    if(!p) {RET(0,2);}
    /* The HLE advertises Windows-1252. Operate on exactly n bytes, including
     * embedded NULs, as CharUpperBuffA requires. */
    for(uint32_t i=0;i<n;i++) {
        unsigned c=p[i];
        if((c>='a' && c<='z') || (c>=0xe0 && c<=0xf6) || (c>=0xf8 && c<=0xfe)) c-=32;
        else if(c==0x9a || c==0x9c || c==0x9e) c-=16;
        else if(c==0xff)c=0x9f;
        p[i]=(unsigned char)c;
    }
    RET(n,2);
}
void gp_register_compat(void) {
    static const win32hle_shim shims[]={
        {"GetVersion",gp_GetVersion},
        {"SystemParametersInfoA",gp_SystemParametersInfoA},
        {"GetCommandLineW",gp_GetCommandLineW},
        {"CharUpperBuffA",gp_CharUpperBuffA},
        {"MessageBoxA",gp_MessageBoxA},
        {NULL,NULL}
    };
    win32hle_register(shims);
}
