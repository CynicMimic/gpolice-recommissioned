/* Native implementation of the 256 sparse MPEG lookup kernels constructed by
 * OEM v1.19.2 sub_004E9F70. This is a fixed algorithm, not an x86 interpreter.
 * The byte template below only recognizes the exact known generator output;
 * neither it nor the guest buffer is ever executed as host machine code. */
#include "movie_kernel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CODE_CAPACITY 0x9c40u
#define TEMPLATE_CAPACITY 320u
static struct {
    uint32_t context, lookup, input, displacement, code, table;
    uint32_t entry[256], length[256];
    uint8_t expected[CODE_CAPACITY];
    int bound;
} family;
static unsigned pending_mask;

void gp_movie_unbind(void) { family.bound=0;pending_mask=0; }

static void fail(const char *reason) {
    fprintf(stderr,"[gpolice] Movie kernel rejected: %s\n",reason);
    abort();
}
static void put32(uint8_t *out, unsigned *n, uint32_t value) {
    for(unsigned i=0;i<4;i++)out[(*n)++]=(uint8_t)(value>>(8*i));
}
static void coefficient(uint8_t *out,unsigned *n,unsigned displacement) {
    out[(*n)++]=0x66;out[(*n)++]=0x8b;
    out[(*n)++]=displacement?0x53:0x13;
    if(displacement)out[(*n)++]=(uint8_t)displacement;
}
static void index_mask(uint8_t *out,unsigned *n) {
    out[(*n)++]=0x81;out[(*n)++]=0xe2;put32(out,n,0x7ff0);
}
static void lookup_address(uint8_t *out,unsigned *n,uint32_t base,unsigned row) {
    out[(*n)++]=0x8d;out[(*n)++]=0xb2;put32(out,n,base+(row<<15));
}
/* Construct a comparison template from the established generator structure.
 * No guest opcode determines a native operation or a control-flow target. */
static unsigned template(uint8_t *out,unsigned mask,uint32_t lookup,uint32_t displacement) {
    unsigned n=0,rows[8],count=0;
    for(unsigned i=0;i<8;i++)if(mask&(1u<<i))rows[count++]=i;
    if(!count){out[n++]=0xc3;return n;}
    coefficient(out,&n,rows[0]*16);index_mask(out,&n);lookup_address(out,&n,lookup,rows[0]);
    unsigned loop=n;
    for(unsigned i=0;i<count;i++) {
        unsigned next=rows[(i+1)%count],last=i+1==count,op=i?0x03:0x8b;
        coefficient(out,&n,next*16+(last?2:0));
        out[n++]=op;out[n++]=0x06;out[n++]=op;out[n++]=0x4e;out[n++]=4;
        index_mask(out,&n);
        out[n++]=op;out[n++]=0x7e;out[n++]=8;
        out[n++]=op;out[n++]=0x6e;out[n++]=12;
        lookup_address(out,&n,lookup,next);
    }
    out[n++]=0x8d;out[n++]=0x14;out[n++]=0xdd;put32(out,&n,displacement);
    static const uint8_t tail[]={0x83,0xc3,2,0x89,2,0x89,0x4a,4,0x89,0x7a,8,0x89,0x6a,12,0xf6,0xc3,15};
    memcpy(out+n,tail,sizeof(tail));n+=sizeof(tail);
    unsigned backwards=n-loop;
    if(backwards<=0x7e){out[n++]=0x75;out[n++]=(uint8_t)(-2-backwards);}
    else {out[n++]=0x0f;out[n++]=0x85;put32(out,&n,(uint32_t)(-6-backwards));}
    out[n++]=0xc3;
    if(n>TEMPLATE_CAPACITY)fail("internal template bound");
    return n;
}

void gp_movie_bind(uint32_t context,uint32_t lookup) {
    family.bound=0;
    uint32_t code=MEM32(0x52b01c),table=MEM32(0x52b018);
    /* These addresses are supplied by the just-completed, compiled original
     * allocator/generator. Bounds reject wraparound and non-guest regions. */
    /* Flat i386 allocations can legitimately be above 2 GiB. Keep the based
     * 64-bit arena limit, but check the full address range in flat mode. */
    const uint64_t end=UINTPTR_MAX==UINT32_MAX ? UINT64_C(0x100000000) : UINT64_C(0x7f000000);
    if(context<0x10000 || context>end-0x3000 || lookup<0x10000 || lookup>end-0x40000 ||
       code<0x10000 || code>end-0x10000 || table<0x10000 || table>end-0x400)
        fail("invalid generation addresses");
    family.context=context;family.lookup=lookup;family.code=code;family.table=table;
    family.input=MEM32(context+0xa0);
    if(family.input&15u)fail("unaligned coefficient base");
    family.displacement=context+0x120u-family.input*8u;
    unsigned position=0;
    for(unsigned mask=0;mask<256;mask++) {
        if(mask) {
            unsigned first=0;while(!(mask&(1u<<first)))first++;
            unsigned prologue=first?16:15;
            while((code+position+prologue)&3)family.expected[position++]=0x90;
        }
        uint8_t expected[TEMPLATE_CAPACITY];
        unsigned n=template(expected,mask,lookup,family.displacement);
        if(position+n>CODE_CAPACITY)fail("generated family exceeds allocation");
        family.entry[mask]=code+position;family.length[mask]=n;
        if(MEM32(table+mask*4)!=family.entry[mask])fail("generated dispatch table differs");
        memcpy(family.expected+position,expected,n);position+=n;
    }
    if(memcmp((const void*)ADDR(code),family.expected,position))fail("generated kernel bytes differ");
    family.bound=1;
    fprintf(stderr,"[gpolice] Bound 256 original movie kernels to native C (%u verified data bytes)\n",position);
}

void gp_movie_execute(unsigned mask,uint32_t lookup,uint32_t displacement) {
    if(mask>255)fail("mask outside finite kernel family");
    if(mask) {
        unsigned rows[8],count=0;
        for(unsigned i=0;i<8;i++)if(mask&(1u<<i))rows[count++]=i;
        g_edx=MEM16(g_ebx+rows[0]*16)&0x7ff0u;
        g_esi=lookup+(rows[0]<<15)+g_edx;
        do {
            for(unsigned i=0;i<count;i++) {
                unsigned next=rows[(i+1)%count],last=i+1==count;
                g_edx=(g_edx&0xffff0000u)|MEM16(g_ebx+next*16+(last?2:0));
                if(!i){g_eax=MEM32(g_esi);g_ecx=MEM32(g_esi+4);}
                else {g_eax+=MEM32(g_esi);g_ecx+=MEM32(g_esi+4);}
                g_edx&=0x7ff0u;
                if(!i){g_edi=MEM32(g_esi+8);g_ebp=MEM32(g_esi+12);}
                else {g_edi+=MEM32(g_esi+8);g_ebp+=MEM32(g_esi+12);}
                g_esi=lookup+(next<<15)+g_edx;
            }
            g_edx=g_ebx*8u+displacement;g_ebx+=2;
            MEM32(g_edx)=g_eax;MEM32(g_edx+4)=g_ecx;
            MEM32(g_edx+8)=g_edi;MEM32(g_edx+12)=g_ebp;
        } while(g_ebx&15u);
        /* Final TEST BL,15: defined flags match, AF is undefined in x86. */
        g_flag_k=FK_NARROW(FK_TEST,24);g_flag_a=(g_ebx&255u)<<24;
        g_flag_b=15u<<24;g_flag_cf=0;
    }
    g_esp+=4; /* original RET; mask zero preserves every other register/flag */
}

static void kernel(void) {
    /* Both original call sites start at input; accepting an even column suffix
     * also preserves the generated loop's actual termination rule. */
    if(pending_mask && ((g_ebx&1u) || g_ebx<family.input || g_ebx-family.input>14))
        fail("coefficient column outside verified block");
    gp_movie_execute(pending_mask,family.lookup,family.displacement);
}

recomp_func_t gp_movie_lookup(uint32_t address) {
    if(!family.bound || address<family.code || address-family.code>=CODE_CAPACITY)return NULL;
    /* No alias survives a decoder/table replacement. Only an exact entry is
     * callable; code interiors, padding, changed table slots/bytes stay misses. */
    if(MEM32(0x52b01c)!=family.code || MEM32(0x52b018)!=family.table)return NULL;
    for(unsigned i=0;i<256;i++)if(family.entry[i]==address) {
        if(MEM32(family.table+i*4)!=address ||
           memcmp((const void*)ADDR(address),family.expected+(address-family.code),family.length[i]))return NULL;
        pending_mask=i;return kernel;
    }
    return NULL;
}
