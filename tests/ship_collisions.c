#include "win32hle.h"
#include "ship_collisions.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
ptrdiff_t g_mem_base;
uint32_t g_eax,g_edx,g_ebx,g_ecx;
static unsigned deflections,sounds;
uint32_t hle_call_guest(uint32_t pc,int n,const uint32_t *args) {
    if(pc==0x41831c) {
        assert(g_eax==0x600000 && g_edx==0x601000 && g_ebx==1234 && n==0);deflections++;
    } else {
        assert(pc==0x43e060 && n==2 && args[0]==1234 && args[1]==0);
        assert(g_eax==0x50fbf4 && g_edx==0x78 && g_ebx==0x100 && g_ecx==0x604000);sounds++;
    }
    return 0;
}
int main(int argc,char **argv) {
    assert(argc==2);unsigned char *memory=calloc(1,0x800000);assert(memory);g_mem_base=(ptrdiff_t)(uintptr_t)memory;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(!fseek(f,32,SEEK_SET));
    assert(fread(memory+0x400000,1,0x110000,f)==0x110000);fclose(f);
    unsigned char original[0x4b0];memcpy(original,memory+0x50a81c,sizeof original);
    assert(gp_ship_collisions_configure(0));assert(!memcmp(original,memory+0x50a81c,sizeof original));
    const uint32_t bits[]={0x4000,0x200,0x10,0x80000,0x8000,0x400,0x20,0x100000};
    const uint32_t mission[]={0x1000,0x80,0x4,0x20000,0x2000,0x100,0x8,0x40000};
    for(unsigned i=0;i<8;i++)assert(!(MEM32(0x50a840)&bits[i]) && !(MEM32(0x50aa70+40*i)&1));
    assert(gp_ship_collisions_configure(1));
    for(unsigned i=0;i<8;i++) {
        assert(MEM32(0x50a840)&bits[i]);assert(MEM32(0x50aa70+40*i)&1);
        assert(gp_ship_collision_player_mask(bits[i])==mission[i]);
        assert(gp_ship_collision_player_mask(mission[i])==mission[i]);
        /* Both directions deliver callbacks, as for mission ships; the precise
         * collision class (+4) remains unchanged for swept hull detection. */
        assert(MEM32(0x50a834)&bits[i]);assert(MEM32(0x50aa64+40*i)&1);
    }
    assert(gp_ship_collision_player_mask(0x80000000)==0x80000000);
    unsigned char enabled[sizeof original];memcpy(enabled,memory+0x50a81c,sizeof enabled);
    assert(gp_ship_collisions_configure(1));assert(!memcmp(enabled,memory+0x50a81c,sizeof enabled));
    uint32_t owner=0x600000,other=0x601000,contact=0x602000,collider=0x603000;
    MEM32(owner)=0x50066c;MEM32(owner+0x34)=collider;MEM32(owner+0x2c)=0x604000;
    MEM32(other+0x18)=0x3eb;MEM32(contact+0x32)=other;MEM32(contact+0x1a)=1;
    g_eax=11;g_edx=22;g_ebx=33;g_ecx=44;
    MEM32(collider+0xc4)=1234;MEM32(collider+0xc8)=0;
    assert(gp_ship_collision_civilian_damage(owner,contact,1234,31)==0);
    MEM32(collider+0xc8)=1;
    assert(gp_ship_collision_civilian_damage(owner,contact,1234,31)==50);
    assert(g_eax==11 && g_edx==22 && g_ebx==33 && g_ecx==44 && sounds==2 && deflections==2);
    MEM32(contact+0x1a)=0x80000000;
    assert(gp_ship_collision_civilian_damage(owner,contact,1234,31)==31);
    assert(sounds==2 && deflections==2);
    assert(gp_ship_collisions_configure(0));assert(!memcmp(original,memory+0x50a81c,sizeof original));
    MEM32(contact+0x1a)=1;
    assert(gp_ship_collision_civilian_damage(owner,contact,1234,31)==31);
    for(unsigned i=0;i<8;i++)assert(gp_ship_collision_player_mask(bits[i])==bits[i]);
    /* Unsupported profile refuses before modifying any byte. */
    MEM32(0x50aa4c)=0;memcpy(original,memory+0x50a81c,sizeof original);
    assert(!gp_ship_collisions_configure(1));assert(!memcmp(original,memory+0x50a81c,sizeof original));
    free(memory);puts("PASS: eight traffic classes, reciprocal callbacks, original response dispatch, repeated damage, register preservation, exact off restoration");
}
