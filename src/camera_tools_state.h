/* Pure state machine: no SDL, guest pointers, allocation or polling. */
#ifndef GP_CAMERA_TOOLS_STATE_H
#define GP_CAMERA_TOOLS_STATE_H
#include "camera_tools_math.h"
#include "input_host.h"
#include <string.h>
struct gp_camera_state {
    GPCameraPose pose;
    int32_t native_position[3];int16_t native_matrix[9];
    unsigned enabled,speed,sensitivity,invert,hud_visible,fov_enabled;
    unsigned active,pose_seen,release_gate,mouse_ready,clock_ready,rearm;
    unsigned last_input,last_pose,generation,has_generation,hot_down,blocked_move;
    unsigned fov_degrees,timestopped;
};
struct gp_camera_context { unsigned now,ordinary,paused,focused,can_detach,pause_action,can_timestop; };
struct gp_camera_action { int suppress,return_cockpit,fov_slot; };
static inline unsigned gp_camera_key(const uint8_t keys[256],unsigned scan) {return !!(keys[scan]&0x80);}
static inline unsigned gp_camera_hotkeys(const uint8_t keys[256]) {
    static const unsigned scans[]={0x3c,0x3d,0x1a,0x1b,0x4f,0x50,0x51,0x4b,0x4c,0x4d,0x47,0x48,0x49,0x4a,0x4e,0x53,0x14};
    unsigned v=0;for(unsigned i=0;i<17;++i)if(gp_camera_key(keys,scans[i]))v|=1u<<i;return v;
}
static inline unsigned gp_camera_move_keys(const uint8_t keys[256]) {
    static const unsigned scans[]={0x11,0x1f,0x1e,0x20,0x39,0x1d,0x2a,0x36};
    unsigned v=0;for(unsigned i=0;i<8;++i)if(gp_camera_key(keys,scans[i]))v|=1u<<i;return v;
}
static inline int gp_camera_any_key(const uint8_t keys[256]) {
    for(unsigned i=0;i<256;++i)if(keys[i]&0x80)return 1;
    return 0;
}
static inline void gp_camera_state_suspend(struct gp_camera_state *s) {
    s->mouse_ready=s->clock_ready=0;s->rearm=1;
    /* Block hotkeys held across a menu/focus transition until their release. */
    s->hot_down=0x1ffff;
}
static inline void gp_camera_state_end(struct gp_camera_state *s) {
    s->active=s->pose_seen=s->release_gate=s->fov_degrees=s->timestopped=0;
    gp_camera_state_suspend(s);
}
static inline void gp_camera_state_configure(struct gp_camera_state *s,int enabled,
    unsigned speed,unsigned sensitivity,int invert,int hud_visible,int fov) {
    memset(s,0,sizeof *s);s->enabled=!!enabled;s->speed=speed>=1000&&speed<=240000?speed:30000;
    s->sensitivity=sensitivity>=1&&sensitivity<=400?sensitivity:100;s->invert=!!invert;
    s->hud_visible=!!hud_visible;s->fov_enabled=!!fov;gp_camera_state_suspend(s);
}
static inline void gp_camera_state_pose(struct gp_camera_state *s,const int32_t p[3],const int16_t m[9],unsigned now) {
    memcpy(s->native_position,p,sizeof s->native_position);memcpy(s->native_matrix,m,sizeof s->native_matrix);
    s->pose_seen=1;s->last_pose=now;
}
static inline struct gp_camera_action gp_camera_state_input(struct gp_camera_state *s,
    const uint8_t keys[256],const struct gp_input_sample *sample,unsigned generation,
    struct gp_camera_context c) {
    struct gp_camera_action a={0,0,-1};unsigned hot=gp_camera_hotkeys(keys),moves=gp_camera_move_keys(keys);
    if(!s->has_generation||s->generation!=generation) {
        s->generation=generation;s->has_generation=1;gp_camera_state_suspend(s);
    }
    unsigned edges=hot&~s->hot_down;s->hot_down=hot;
    if(s->rearm){s->blocked_move=moves;s->rearm=0;}
    s->blocked_move&=moves;moves&=~s->blocked_move;
    if(!c.ordinary&&!c.paused) {
        if(s->active||s->timestopped){s->active=s->timestopped=0;s->release_gate=1;}
        s->mouse_ready=s->clock_ready=0;s->rearm=1;return a;
    }
    if(c.paused||!c.focused||c.pause_action) {
        s->mouse_ready=s->clock_ready=0;s->rearm=1;
        if(!c.paused&&(s->active||s->release_gate||s->timestopped))a.suppress=1;
        return a; /* Original pause navigation stays in control. */
    }
    if((edges&(1u<<16))&&(c.can_timestop||s->timestopped)) {
        s->timestopped=!s->timestopped;
        /* Never release a held aircraft action when time resumes. */
        s->release_gate=1;
    }
    if(s->timestopped)a.suppress=1;
    if(edges&2u)s->hud_visible=!s->hud_visible;
    if(s->fov_enabled)for(unsigned i=0;i<12;++i)if(edges&(1u<<(i+4))){a.fov_slot=(int)i;break;}
    if(s->enabled&&(edges&1u)&&(s->active||(s->pose_seen&&c.now-s->last_pose<500&&c.can_detach))) {
        s->active=!s->active;s->mouse_ready=s->clock_ready=0;s->blocked_move=gp_camera_move_keys(keys);moves=0;
        if(s->active)gp_camera_seed(&s->pose,s->native_position,s->native_matrix);
        else {s->release_gate=1;a.return_cockpit=1;}
    }
    if(!s->active) {
        if(s->release_gate) {
            a.suppress=1;
            /* Failed acquisition is not proof that held mouse buttons released. */
            if(sample->valid&&sample->generation==generation&&!sample->buttons&&!gp_camera_any_key(keys))s->release_gate=0;
        }
        return a;
    }
    a.suppress=1;
    if(edges&4u)s->speed=s->speed/2<1000?1000:s->speed/2;
    if(edges&8u)s->speed=s->speed>120000?240000:s->speed*2;
    unsigned elapsed=s->clock_ready?c.now-s->last_input:0;s->last_input=c.now;s->clock_ready=1;
    if(elapsed>100)elapsed=100;
    if(!sample->valid||sample->generation!=generation){s->mouse_ready=0;return a;}
    if(!s->mouse_ready){s->mouse_ready=1;return a;}
    int dx=sample->x,dy=sample->y;
    if(dx < -4096||dx>4096||dy < -4096||dy>4096)dx=dy=0;
    if(s->invert)dy=-dy;
    double boost=moves&0xc0u?4.0:1.0;
    gp_camera_step(&s->pose,dx,dy,s->sensitivity/100.0,
        !!(moves&8)-!!(moves&4),!!(moves&1)-!!(moves&2),!!(moves&16)-!!(moves&32),
        s->speed*boost*elapsed/1000.0);
    return a;
}
#endif
