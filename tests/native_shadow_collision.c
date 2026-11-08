#include "shadows/native_shadow_collision.h"
#include "win32hle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

uint32_t g_eax=7,g_ebx=8,g_ecx=9,g_edx=10;
static unsigned char guest[256];
static uint32_t next=0x1000;
static uint32_t mark_seen,called;
static int valid_hit=1;
uint32_t hle_scratch_mark(void){mark_seen=next;return next;}
uint32_t hle_scratch(uint32_t n){uint32_t at=next;next+=n;assert(next<=0x1100);memset(guest+at-0x1000,0,n);return at;}
uint32_t hle_scratch_copy(const void *src,uint32_t n){uint32_t at=hle_scratch(n);memcpy(guest+at-0x1000,src,n);return at;}
void hle_scratch_release(uint32_t mark){assert(mark==mark_seen);next=mark;}
int hle_vm_read(uint32_t va,void *out,size_t n){
    if(va==0x51e30c&&n==4){uint32_t p=0x1234;memcpy(out,&p,4);return 1;}
    if(va<0x1000||va+n>0x1100)return 0;
    memcpy(out,guest+va-0x1000,n);return 1;
}
uint32_t hle_call_guest(uint32_t va,int n,const uint32_t *args){
    assert(va==0x47fef4&&n==2&&args[0]==1&&g_eax==3&&g_ecx==200000);
    int32_t origin[3],direction[3];
    assert(hle_vm_read(g_edx,origin,sizeof origin));
    assert(hle_vm_read(g_ebx,direction,sizeof direction));
    assert(origin[0]==100&&origin[1]==2000&&origin[2]==-100);
    assert(direction[0]==0&&direction[1]==-256&&direction[2]==0);
    uint8_t *raw=guest+args[1]-0x1000;
    int32_t drop=750;int16_t normal[3]={0,16384,0};
    if(valid_hit==2)normal[1]=100;
    memcpy(raw,&drop,4);memcpy(raw+8,normal,sizeof normal);
    g_eax=g_ebx=g_ecx=g_edx=0xdeadbeef;called++;
    return valid_hit!=0;
}
int main(void){
    uint32_t world=3;int32_t origin[3]={100,2000,-100};GPShadowReceiverHit hit={0};
    assert(gp_native_shadow_collision_query(&world,origin,200000,&hit));
    assert(called==1&&hit.y==1250&&hit.normal[1]==16384);
    assert(g_eax==7&&g_ebx==8&&g_ecx==9&&g_edx==10&&next==0x1000);
    valid_hit=2;assert(!gp_native_shadow_collision_query(&world,origin,200000,&hit));
    valid_hit=0;assert(!gp_native_shadow_collision_query(&world,origin,200000,&hit));
    assert(!gp_native_shadow_collision_query(&world,origin,200001,&hit));
    assert(called==3&&next==0x1000);
    puts("Native C060 original collision ABI and fail-closed guards passed");
}
