/* Test-only libei input, confined to the caller's private compositor. */
#define _GNU_SOURCE
#include <libei.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int number(const char *arg,double *result,double lo,double hi) {
    char *end;errno=0;*result=strtod(arg,&end);
    return !errno && end!=arg && !*end && isfinite(*result) && *result>=lo && *result<=hi;
}

int main(int argc,char **argv) {
    char socket[PATH_MAX],runtime[PATH_MAX],parent[PATH_MAX],*end;
    const char *base=getenv("XDG_RUNTIME_DIR");struct stat st;
    if(argc<4 || !base || !realpath(base,runtime) ||
       strncmp(runtime,"/tmp/gpolice-private-audio-",sizeof("/tmp/gpolice-private-audio-")-1) ||
       !realpath(argv[1],socket) || stat(socket,&st) || !S_ISSOCK(st.st_mode)) return 2;
    snprintf(parent,sizeof parent,"%s",socket);
    char *slash=strrchr(parent,'/');if(!slash)return 2;*slash=0;
    if(strcmp(parent,runtime))return 2;
    enum {KEY,MOVE,ABSOLUTE,BUTTON,CLICK} mode=KEY;
    double x=0,y=0;long code=0,duration=60;
    if(!strcmp(argv[2],"--move"))mode=MOVE;
    else if(!strcmp(argv[2],"--absolute"))mode=ABSOLUTE;
    else if(!strcmp(argv[2],"--button"))mode=BUTTON;
    else if(!strcmp(argv[2],"--click"))mode=CLICK;
    if(mode==KEY || mode==BUTTON) {
        int index=mode==KEY?2:3;
        if(argc!=index+2)return 2;
        errno=0;code=strtol(argv[index],&end,10);
        if(errno || end==argv[index] || *end || code<1 || code>(mode==KEY?767:3))return 2;
        errno=0;duration=strtol(argv[index+1],&end,10);
        if(errno || end==argv[index+1] || *end || duration<10 || duration>2000)return 2;
        if(mode==BUTTON)code=0x110+code-1; /* left, right, middle */
    } else {
        if(argc!=(mode==CLICK?6:5) || !number(argv[3],&x,mode==MOVE?-16384:0,16384) || !number(argv[4],&y,mode==MOVE?-16384:0,16384))return 2;
        if(mode==CLICK) {
            errno=0;duration=strtol(argv[5],&end,10);
            if(errno || end==argv[5] || *end || duration<10 || duration>2000)return 2;
            code=0x110;
        }
    }
    enum ei_device_capability cap=mode==KEY?EI_DEVICE_CAP_KEYBOARD:mode==MOVE?EI_DEVICE_CAP_POINTER:mode==BUTTON?EI_DEVICE_CAP_BUTTON:EI_DEVICE_CAP_POINTER_ABSOLUTE;
    struct ei *e=ei_new_sender(NULL);if(!e)return 3;
    ei_configure_name(e,"G-Police private Wayland input probe");
    if(ei_setup_backend_socket(e,socket)){ei_unref(e);return 3;}
    struct ei_device *keyboard=NULL;struct pollfd fd={ei_get_fd(e),POLLIN,0};
    for(int n=0;n<20 && !keyboard;n++) {
        ei_dispatch(e);struct ei_event *event;
        while((event=ei_get_event(e))) {
            if(ei_event_get_type(event)==EI_EVENT_SEAT_ADDED)
                ei_seat_bind_capabilities(ei_event_get_seat(event),EI_DEVICE_CAP_KEYBOARD,EI_DEVICE_CAP_POINTER,EI_DEVICE_CAP_POINTER_ABSOLUTE,EI_DEVICE_CAP_BUTTON,NULL);
            if(!keyboard && ei_event_get_type(event)==EI_EVENT_DEVICE_RESUMED &&
               ei_device_has_capability(ei_event_get_device(event),cap) &&
               (mode!=CLICK || ei_device_has_capability(ei_event_get_device(event),EI_DEVICE_CAP_BUTTON)))
                keyboard=ei_device_ref(ei_event_get_device(event));
            ei_event_unref(event);
        }
        if(!keyboard)poll(&fd,1,50);
    }
    if(!keyboard){ei_unref(e);return 4;}
    ei_device_start_emulating(keyboard,1);
    if(mode==MOVE)ei_device_pointer_motion(keyboard,x,y);
    else if(mode==ABSOLUTE || mode==CLICK)ei_device_pointer_motion_absolute(keyboard,x,y);
    if(mode==MOVE || mode==ABSOLUTE || mode==CLICK) {
        ei_device_frame(keyboard,ei_now(e));ei_dispatch(e);usleep(50000);
    }
    if(mode==KEY || mode==BUTTON || mode==CLICK) {
        if(mode==KEY)ei_device_keyboard_key(keyboard,(unsigned)code,true);
        else ei_device_button_button(keyboard,(unsigned)code,true);
        ei_device_frame(keyboard,ei_now(e));ei_dispatch(e);
        usleep((useconds_t)duration*1000);
        if(mode==KEY)ei_device_keyboard_key(keyboard,(unsigned)code,false);
        else ei_device_button_button(keyboard,(unsigned)code,false);
        ei_device_frame(keyboard,ei_now(e));ei_dispatch(e);
    }
    usleep(50000);ei_device_stop_emulating(keyboard);ei_dispatch(e);usleep(50000);
    ei_device_unref(keyboard);ei_unref(e);return 0;
}
