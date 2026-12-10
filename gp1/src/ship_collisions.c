#include "win32hle.h"
#include "ship_collisions.h"

static int civilian_enabled, civilian_requested;
static void (*mission_hook)(int begin,int shipped_demo);
/* Four hull classes in each of the two ambient traffic families. Their mission
 * vehicle equivalents retain the same class ordering. Only player pairs change. */
static const uint32_t traffic_bits[8]={0x4000,0x200,0x10,0x80000,0x8000,0x400,0x20,0x100000};
static const uint32_t mission_bits[8]={0x1000,0x80,0x4,0x20000,0x2000,0x100,0x8,0x40000};
/* The menu saves between missions. Mission entry applies the preference after
 * identifying an attract demo, before any new colliders are constructed. */
void gp_ship_collision_set_preference(int enabled) {civilian_requested=!!enabled;}
int gp_ship_collision_preference(void) {return civilian_requested;}
int gp_ship_collision_effective(void) {return civilian_enabled;}
/* Observers of the two lifecycle seams; the attract diagnostic log uses it. */
void gp_ship_collision_set_mission_hook(void (*hook)(int begin,int shipped_demo)) {mission_hook=hook;}
int gp_ship_collisions_configure(int enabled) {
    /* Validate the unmodified identity/mask fields before changing any data.
     * The OEM constructor recomputes +24; set it here too for early pair queries. */
    if(MEM32(0x50a81c)!=1 || MEM32(0x50a820)!=0x800000)return 0;
    for(unsigned i=0;i<8;i++)
        if(MEM32(0x50aa4c+40*i)!=traffic_bits[i])return 0;
    civilian_requested=!!enabled;
    gp_ship_collision_attract(0);
    return 1;
}
void gp_ship_collision_attract(int active) {
    /* Common teardown 0x458c2a and ordinary mission entry pass 0 here. */
    if(!active && mission_hook)mission_hook(0,0);
    int enabled=civilian_requested && !active;
    const unsigned fields[]={8,20,24,36};
    for(unsigned j=0;j<4;j++) {
        uint32_t p=0x50a81c+fields[j];
        if(enabled)MEM32(p)|=0x18c630;else MEM32(p)&=~0x18c630u;
        for(unsigned i=0;i<8;i++) {
            p=0x50aa4c+40*i+fields[j];
            if(enabled)MEM32(p)|=1;else MEM32(p)&=~1u;
        }
    }
    civilian_enabled=!!enabled;
}
/* The OEM loader has converted selectors 48..52 to zero-based 47..51
 * before this seam. Native recordings have their own buffer and mission. */
void gp_ship_collision_mission_begin(void) {
    uint32_t mission=MEM32(0x509e88), index=MEM32(0x505350);
    int shipped=MEM32(0x509e64) && !MEM32(0x509e68) && index>=1 && index<=5 && mission>=47 && mission<=51;
    gp_ship_collision_attract(shipped);
    if(mission_hook)mission_hook(1,shipped);
}
uint32_t gp_ship_collision_player_mask(uint32_t owner,uint32_t mask) {
    if(!civilian_enabled || !owner)return mask;
    /* Only the normal player profile gained new traffic pairs. The original
     * special/road-vehicle profile already has its own ambient response:
     * remapping it skips deflection and can destroy Secret 6 before control. */
    uint32_t collider=MEM32(owner+0x34);
    if(!collider || MEM32(collider+0x18)!=0x50a81c)return mask;
    uint32_t result=mask&~0x18c630u;
    for(unsigned i=0;i<8;i++)if(mask&traffic_bits[i])result|=mission_bits[i];
    return result;
}
uint32_t gp_ship_collision_civilian_damage(uint32_t owner,uint32_t contact,
                                         uint32_t time,uint32_t original_damage) {
    if(!civilian_enabled || !(MEM32(contact+0x1a)&1) ||
       MEM32(owner)!=0x50066c)return original_damage;
    uint32_t other=MEM32(contact+0x32), collider=MEM32(owner+0x34);
    if(!other || MEM32(other+0x18)!=0x3eb || !collider)return original_damage;
    /* OEM mission contact 417D7C..417DB8: deflect both bodies, play its contact
     * sound, and lose 50 health only on a repeated callback at this timestamp.
     * 41831C uses common entity/transform fields, never mission-only storage. */
    uint32_t a=g_eax,d=g_edx,b=g_ebx,c=g_ecx;
    g_eax=owner;g_edx=other;g_ebx=time;
    hle_call_guest(0x41831c,0,NULL);
    g_eax=0x50fbf4;g_edx=0x78;g_ebx=0x100;g_ecx=MEM32(owner+0x2c);
    uint32_t args[2]={time,0};
    hle_call_guest(0x43e060,2,args);
    g_eax=a;g_edx=d;g_ebx=b;g_ecx=c;
    return MEM32(collider+0xc4)==time && MEM32(collider+0xc8)>0 ? 50 : 0;
}
