/* GP1 PC OEM 1.19.2. The game still dispatches its own effect masks and
 * computes the parameters, including changes while a weapon is firing.
 * Serve just the IDirectInputEffect calls used by that code. */
#include "force_feedback.h"
#include "../../shared/stick_force.h"
#include "win32hle.h"
#include <SDL2/SDL.h>
#include <string.h>

static SDL_mutex *lock;
static SDL_atomic_t active;
static uint32_t seed=1, objects[STICK_SLOTS];
static StickForce effects[STICK_SLOTS];

/* Initial slots in address order (0x53da80 through 0x53daa0). The setup
 * sequence at 0x482b8f constructs these in a different order. Runtime changes
 * arrive in SetParameters. The PC driver-specific four-byte force at 0x53da84
 * is a signed, directed load. */
static const StickForce initial[STICK_SLOTS]={
    {STICK_SINE,500000,500000,.magnitude=10000,.gain=10000},
    {STICK_CONSTANT,UINT32_MAX,.gain=10000},
    {STICK_SAW_DOWN,UINT32_MAX,70000,.magnitude=4000,.gain=10000},
    {STICK_SINE,500000,150000,.fade=200000,.magnitude=10000,.gain=10000},
    {STICK_SINE,UINT32_MAX,1000000,.magnitude=10000,.gain=10000},
    {STICK_SQUARE,200000,200000,.magnitude=10000,.gain=10000},
    {STICK_SAW_DOWN,500000,20000,.fade=500000,.magnitude=5000,.gain=10000},
    {STICK_SINE,500000,150000,.fade=300000,.magnitude=5000,.gain=10000},
    {STICK_SPRING,UINT32_MAX,.magnitude=10000,.gain=10000}
};

uint32_t gp_force_active(void) {return SDL_AtomicGet(&active);}
uint32_t gp_force_random(void) {
    seed=seed*0x41c64e6du+0x3039u;
    return (seed>>16)&0x7fff;
}

static unsigned object_slot(void) {
    for(unsigned i=0;i<STICK_SLOTS;i++)if(objects[i]==A32(0))return i;
    return STICK_SLOTS;
}

/* Read only fields selected by DIEP_* flags. Several OEM partial updates
 * deliberately leave other pointers in the stack record unspecified. */
static int parameters(StickForce *f,uint32_t address,uint32_t flags) {
    uint32_t d[13];
    if(!hle_vm_read(address,d,sizeof d) || d[0]!=sizeof d)return 0;
    if(flags&1)f->duration=d[2];
    if(flags&4)f->gain=(int32_t)d[4];
    if(flags&0x40) {
        if((d[1]&0x70)!=0x20 || !hle_vm_read(d[9],&f->direction,4))return 0;
    }
    if(flags&0x80) {
        uint32_t env[5]={0};
        if(d[10] && !hle_vm_read(d[10],env,sizeof env))return 0;
        f->attack_level=env[1];f->attack=env[2];
        f->fade_level=env[3];f->fade=env[4];
    }
    if(flags&0x100) {
        uint32_t v[4];
        if(f->wave==STICK_CONSTANT) {
            if(d[11]!=4 || !hle_vm_read(d[12],&f->magnitude,4))return 0;
        } else {
            if(d[11]!=sizeof v || !hle_vm_read(d[12],v,sizeof v))return 0;
            f->magnitude=v[0];f->offset=v[1];f->phase=v[2];f->period=v[3];
        }
    }
    return 1;
}
static void set_parameters(void) {
    unsigned i=object_slot();
    if(i>=STICK_SLOTS)RET(0x80070057u,3);
    StickForce next=effects[i];
    if(!parameters(&next,A32(1),A32(2)))RET(0x80070057u,3);
    SDL_LockMutex(lock);
    effects[i]=next;
    uint32_t now=SDL_GetTicks();
    if(gp_force_active()) {
        if(next.wave==STICK_CONSTANT && !next.magnitude)stick_stop(i);
        /* Only the combined magnitude/direction call at 4C3A88 starts
         * the directed load. A later gain or direction edit must not
         * re-arm a stopped force. Periodic effects get a separate Start. */
        else if((next.wave==STICK_CONSTANT && (A32(2)&0x100)) || stick_playing(i,now))
            stick_play(i,&next,now,1);
    }
    SDL_UnlockMutex(lock);
    RET(0,3);
}
static void start(void) {
    unsigned i=object_slot();
    SDL_LockMutex(lock);
    if(i<STICK_SLOTS && gp_force_active())stick_play(i,&effects[i],SDL_GetTicks(),0);
    SDL_UnlockMutex(lock);
    RET(0,3);
}
static void stop(void) {
    unsigned i=object_slot();
    SDL_LockMutex(lock);
    if(i<STICK_SLOTS)stick_stop(i);
    SDL_UnlockMutex(lock);
    RET(0,1);
}
static void status(void) {
    unsigned i=object_slot();
    if(i>=STICK_SLOTS || !A32(1))RET(0x80070057u,2);
    SDL_LockMutex(lock);
    MEM32(A32(1))=stick_playing(i,SDL_GetTicks());
    SDL_UnlockMutex(lock);
    RET(0,2);
}
static void unsupported(void) {hle_fatal("Unexpected PC force-feedback method");}
static void prepare(void) {
    static const win32hle_shim methods[]={
        {"gp.FF.Query",unsupported},{"gp.FF.AddRef",unsupported},{"gp.FF.Release",unsupported},
        {"gp.FF.Initialize",unsupported},{"gp.FF.GetGuid",unsupported},{"gp.FF.GetParameters",unsupported},
        {"gp.FF.SetParameters",set_parameters},{"gp.FF.Start",start},{"gp.FF.Stop",stop},
        {"gp.FF.GetStatus",status},{NULL,NULL}
    };
    uint32_t table=hle_com_vtable(methods);
    for(unsigned i=0;i<STICK_SLOTS;i++)objects[i]=hle_com_new(table,8);
}

/* Called with the input lock. Only the flight thread touches guest memory.
 * Focus and removal events can stop hardware from SDL's event watch. */
void gp_force_pause(void) {
    if(!SDL_AtomicSet(&active,0))return;
    for(unsigned i=0;i<STICK_SLOTS;i++)stick_stop(i);
}
void gp_force_flight(SDL_mutex *mutex) {
    if(!stick_connected())return;
    if(!gp_force_active()) {
        lock=mutex;
        if(!objects[0])prepare();
        memcpy(effects,initial,sizeof effects);
        for(unsigned i=0;i<STICK_SLOTS;i++) {
            MEM32(0x53da80+4*i)=objects[i];
            MEM32(0x53be48+4*i)=1;
        }
        /* Mark the shared waveform dirty and release the three sustained
         * weapon latches so a held weapon can re-arm after a pause. */
        MEM32(0x53daa4)=1;
        MEM32(0x5095dc)=MEM32(0x5095e4)=MEM32(0x5095e8)=0;
        SDL_AtomicSet(&active,1);
    }
    stick_refresh(SDL_GetTicks());
}
