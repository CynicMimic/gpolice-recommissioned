#include "../src/render/engine_live_material.h"
#include <assert.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

static gp_engine_material_owner owner;
static unsigned writes;
static uint32_t seen_address;
static size_t seen_size;
static uint8_t seen_bytes[16];
static int fail_write;

static int mirror(void *context,uint32_t address,const void *bytes,size_t size){
    (void)context;
    ++writes;seen_address=address;seen_size=size;
    assert(size==sizeof seen_bytes);
    memcpy(seen_bytes,bytes,size);
    if(fail_write){
        /* The owner globals must not be committed before the guest mirror. */
        assert(owner.scene_globals.cache_word==0xaabbccdd);
        assert(owner.scene_globals.desired_word==0x11223344);
        return 0;
    }
    return 1;
}

/* Draws are outside the scope of this mirror test. */
uint32_t gp_engine_material_owner_missing(const gp_engine_material_owner *unused){(void)unused;return 0;}
int gp_engine_material_resolve(const gp_engine_material_state *state,int texture,int keyed,int uniform,
    gp_render_material *out,char *error,size_t size){
    (void)state;(void)texture;(void)keyed;(void)uniform;(void)out;(void)error;(void)size;return 0;
}
int gp_render_draw_material(const gp_render_material *material,uint32_t texture,const gp_render_vertex *v,
    size_t n,const uint32_t *idx,size_t ni,float visibility,const uint8_t fog[3]){
    (void)material;(void)texture;(void)v;(void)n;(void)idx;(void)ni;(void)visibility;(void)fog;return 0;
}
int gp_render_lines_material(const gp_render_material *material,const gp_render_vertex *v,size_t n){
    (void)material;(void)v;(void)n;return 0;
}
int gp_render_draw_fans(const gp_render_material *material,uint32_t texture,const gp_render_fan *fans,size_t count,
    float visibility,const uint8_t fog[3]){
    (void)material;(void)texture;(void)fans;(void)count;(void)visibility;(void)fog;return 0;
}

int main(void){
    owner.initialized=1;
    owner.current.current_state_word=0x12345678;
    owner.current.current_device_texture_token=0x90abcdef;
    owner.desired_state_word=0x87654321;
    owner.desired_device_texture_token=0xfedcba09;
    owner.scene_globals.cache_word=0xaabbccdd;
    owner.scene_globals.desired_word=0x11223344;
    gp_oem_memory memory={0};memory.write=mirror;
    gp_native_material_bind(&owner,&memory);
    gp_native_material_commit();
    const uint8_t expected[]={0x78,0x56,0x34,0x12,0xef,0xcd,0xab,0x90,
        0x21,0x43,0x65,0x87,0x09,0xba,0xdc,0xfe};
    assert(writes==1 && seen_address==0x57963c && seen_size==16);
    assert(memcmp(seen_bytes,expected,16)==0);
    assert(owner.scene_globals.cache_word==owner.current.current_state_word);
    assert(owner.scene_globals.desired_word==owner.desired_state_word);

    owner.scene_globals.cache_word=0xaabbccdd;
    owner.scene_globals.desired_word=0x11223344;
    fail_write=1;
    struct rlimit core={0,0};assert(setrlimit(RLIMIT_CORE,&core)==0);
    pid_t child=fork();assert(child>=0);
    if(child==0){FILE *quiet=freopen("/dev/null","w",stderr);assert(quiet);gp_native_material_commit();_exit(99);}
    int status=0;assert(waitpid(child,&status,0)==child);
    assert(WIFSIGNALED(status)&&WTERMSIG(status)==SIGABRT);
    gp_native_material_bind(NULL,NULL);
    puts("native material commit: one contiguous checked write, ordered bytes, failure abort");
    return 0;
}
