/* Linux input output only. SDL retains input, device selection and rumble.
 * Use the event node owned by the selected stick, never scan unrelated devices.
 * Unlike SDL2 haptics, evdev also exposes the square wave used for collisions.
 * Other systems get the empty implementation at the end and keep rumble. */
#include "stick_force.h"
#ifdef __linux__
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define WORD_BITS (8 * sizeof(unsigned long))
static unsigned long caps[(FF_CNT+WORD_BITS-1)/WORD_BITS];
static int device=-1;
static unsigned percent;
static unsigned warned, skipped;
typedef struct {
    int id, continuous;
    uint32_t start, length;
} Playing;
static Playing slots[STICK_SLOTS];

static int supports(unsigned bit) {
    return (caps[bit/WORD_BITS] >> (bit%WORD_BITS)) & 1;
}
static int command(int id,int start) {
    struct input_event e={.type=EV_FF,.code=id,.value=start};
    ssize_t result;
    do result=write(device,&e,sizeof e); while(result<0 && errno==EINTR);
    return result==sizeof e;
}
static void discard(Playing *s) {
    if(s->id<0)return;
    if(s->length)command(s->id,0);
    ioctl(device,EVIOCRMFF,s->id);
    *s=(Playing){.id=-1};
}
void stick_close(void) {
    if(device<0)return;
    for(unsigned i=0;i<STICK_SLOTS;i++)discard(&slots[i]);
    close(device);
    device=-1;
}
int stick_connected(void) {return device>=0;}

int stick_open(const char *path,unsigned vendor,unsigned product,unsigned strength) {
    stick_close();
    if(!strength || strength>100)return 0;
    const char prefix[]="/dev/input/event";
    if(!path || strncmp(path,prefix,sizeof prefix-1) || !path[sizeof prefix-1] ||
       path[sizeof prefix-1+strspn(path+sizeof prefix-1,"0123456789")]) {
        fprintf(stderr,"[force] Selected joystick has no Linux event path. Keeping rumble.\n");
        return 0;
    }
    int fd=open(path,O_RDWR|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0) {
        fprintf(stderr,"[force] Cannot open selected joystick for feedback: %s. Keeping rumble.\n",strerror(errno));
        return 0;
    }
    struct input_id id={0};
    int room=0;
    memset(caps,0,sizeof caps);
    if(ioctl(fd,EVIOCGID,&id)<0 || (vendor && vendor!=id.vendor) || (product && product!=id.product) ||
       ioctl(fd,EVIOCGBIT(EV_FF,sizeof caps),caps)<0 || ioctl(fd,EVIOCGEFFECTS,&room)<0 || room<=0 ||
       !(supports(FF_CONSTANT) || supports(FF_SPRING) ||
         (supports(FF_PERIODIC) && (supports(FF_SINE)||supports(FF_SAW_DOWN)||supports(FF_SQUARE))))) {
        close(fd);
        fprintf(stderr,"[force] No usable stick effects on selected joystick. Keeping rumble.\n");
        return 0;
    }
    device=fd;
    percent=strength;
    warned=skipped=0;
    for(unsigned i=0;i<STICK_SLOTS;i++)slots[i]=(Playing){.id=-1};
    fprintf(stderr,"[force] Joystick at %u%%, %d slots, constant %d spring %d sine %d square %d saw-down %d\n",
        percent,room,supports(FF_CONSTANT),supports(FF_SPRING),supports(FF_SINE),supports(FF_SQUARE),supports(FF_SAW_DOWN));
    return 1;
}

static int clamp(int n,int lo,int hi) { return n<lo?lo:n>hi?hi:n; }
static int scale(int n,int gain) {
    return (int)((int64_t)clamp(n,-10000,10000)*clamp(gain,0,10000)*percent*32767/10000000000LL);
}
static uint16_t milliseconds(uint32_t us) {
    return (uint16_t)clamp(us/1000,us!=0,32767);
}
static uint16_t angle(int n) {
    return (uint16_t)(((int64_t)(n%36000)*65536)/36000);
}
static int convert(struct ff_effect *e,const StickForce *f) {
    e->direction=angle(f->direction);
    /* Bound even a latched effect if flight polling stalls. Never change
     * device-wide gain or autocentre, which would affect other applications. */
    e->replay.length=f->duration==UINT32_MAX?2000:milliseconds(f->duration);
    if(!e->replay.length)return 0;
    int level=scale(f->magnitude,f->gain);
    struct ff_envelope envelope={
        .attack_length=milliseconds(f->attack),.fade_length=milliseconds(f->fade),
        .attack_level=scale(clamp(f->attack_level,0,10000),f->gain),
        .fade_level=scale(clamp(f->fade_level,0,10000),f->gain)
    };
    if(f->wave==STICK_SPRING) {
        if(!supports(FF_SPRING))return 0;
        e->type=FF_SPRING;
        for(int i=0;i<2;i++)e->u.condition[i]=(struct ff_condition_effect){
            .right_saturation=65535,.left_saturation=65535,.right_coeff=level,.left_coeff=level};
    } else if(f->wave==STICK_CONSTANT) {
        if(!supports(FF_CONSTANT))return 0;
        e->type=FF_CONSTANT;
        e->u.constant=(struct ff_constant_effect){.level=level,.envelope=envelope};
    } else {
        unsigned wave=f->wave==STICK_SQUARE?FF_SQUARE:f->wave==STICK_SAW_DOWN?FF_SAW_DOWN:FF_SINE;
        if(!supports(FF_PERIODIC) || !f->period)return 0;
        if(!supports(wave)) {
            if(!supports(FF_SINE))return 0;
            wave=FF_SINE;
        }
        e->type=FF_PERIODIC;
        e->u.periodic=(struct ff_periodic_effect){.waveform=wave,.period=milliseconds(f->period),
            .magnitude=level,.offset=scale(f->offset,f->gain),.phase=angle(f->phase),.envelope=envelope};
    }
    return 1;
}

int stick_playing(unsigned slot,uint32_t now) {
    const Playing *s=&slots[slot];
    return device>=0 && s->length && (uint32_t)(now-s->start)<s->length;
}
void stick_stop(unsigned slot) {
    Playing *s=&slots[slot];
    if(device<0 || !s->length)return;
    if(!command(s->id,0))discard(s);
    s->length=0;
}
int stick_play(unsigned slot,const StickForce *f,uint32_t now,int update) {
    if(device<0)return 0;
    Playing *s=&slots[slot];
    struct ff_effect e={.id=s->id};
    if(!convert(&e,f)) {
        unsigned bit=1u<<f->wave;
        if(!(skipped&bit))fprintf(stderr,"[force] Skipping unsupported or empty effect in slot %u.\n",slot);
        skipped|=bit;
        return 0;
    }
    int running=stick_playing(slot,now);
    if(ioctl(device,EVIOCSFF,&e)<0) {
        /* Small devices may need an expired slot reclaimed or a fresh upload
         * to change direction. Never evict a different, live force. */
        for(unsigned i=0;i<STICK_SLOTS;i++)if(i==slot || !stick_playing(i,now))discard(&slots[i]);
        running=0;
        e.id=-1;
        if(ioctl(device,EVIOCSFF,&e)<0)goto failed;
    }
    s->id=e.id;
    if(!running || !update) {
        if(!command(s->id,1))goto failed;
        s->start=now;
    }
    s->length=e.replay.length;
    s->continuous=f->duration==UINT32_MAX;
    return 1;
failed:
    if(!warned)fprintf(stderr,"[force] Stick effect failed: %s\n",strerror(errno));
    warned=1;
    discard(s);
    return 0;
}
void stick_refresh(uint32_t now) {
    for(unsigned i=0;i<STICK_SLOTS;i++) {
        Playing *s=&slots[i];
        if(!s->length)continue;
        if(!stick_playing(i,now))s->length=0;
        else if(s->continuous && now-s->start>=1500) {
            if(command(s->id,1))s->start=now;
            else discard(s);
        }
    }
}
#else
#include <stdio.h>

int stick_open(const char *path,unsigned vendor,unsigned product,unsigned strength) {
    (void)path;(void)vendor;(void)product;
    if(strength)fprintf(stderr,"[force] Stick forces are only available on Linux. Keeping rumble.\n");
    return 0;
}
int stick_connected(void) {return 0;}
void stick_close(void) {}
int stick_play(unsigned slot,const StickForce *force,uint32_t now,int update) {
    (void)slot;(void)force;(void)now;(void)update;
    return 0;
}
int stick_playing(unsigned slot,uint32_t now) {(void)slot;(void)now;return 0;}
void stick_stop(unsigned slot) {(void)slot;}
void stick_refresh(uint32_t now) {(void)now;}
#endif
