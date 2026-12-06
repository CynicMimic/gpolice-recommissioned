#include "bindings.h"
#include <SDL2/SDL.h>

const GPAction gp_actions[GP_ACTION_COUNT]={
#define FLIGHT(id,label,key,pad) {#id,label,key,pad,0},
#define MENU(id,label,pad,keyscan) {#id,label,NULL,pad,0},
#define DEBUG_ACTION(id,label,scan) {#id,label,NULL,0,scan},
#include "binding_actions.inc"
#undef FLIGHT
#undef MENU
#undef DEBUG_ACTION
};
void gp_mouse_label(int code,char *out,size_t size) {
    static const char *const names[]={"","Left Click","Right Click","Middle"};
    static const char *const wheel[]={"Wheel up","Wheel down","Wheel left","Wheel right"};
    if(code>=0 && code<4)snprintf(out,size,"%s",names[code]);
    else if(code>=9 && code<=12)snprintf(out,size,"%s",wheel[code-9]);
    else snprintf(out,size,"Mouse %d",code>12?code-4:code);
}
void gp_pad_label(int code,char *out,size_t size) {
    static const char *const buttons[]={"","South (A)","East (B)","West (X)","North (Y)","Back / Select",
        "Guide","Start","Left stick click","Right stick click","Left bumper","Right bumper",
        "D-pad up","D-pad down","D-pad left","D-pad right","Misc","Paddle 1","Paddle 2","Paddle 3","Paddle 4","Touchpad"};
    static const char *const axes[]={"LS left","LS right","LS forward","LS back","RS left","RS right","RS forward","RS back","LT -","Left trigger","RT -","Right trigger"};
    if(code>=0 && code<(int)(sizeof buttons/sizeof *buttons))snprintf(out,size,"%s",buttons[code]);
    else if(code>=GP_PAD_AXIS && code<GP_PAD_AXIS+12)snprintf(out,size,"%s",axes[code-GP_PAD_AXIS]);
    else if(code>=GP_RAW_HAT) {
        static const char *const directions[]={"up","right","down","left"};
        snprintf(out,size,"Hat %d %s",1+(code-GP_RAW_HAT)/4,directions[(code-GP_RAW_HAT)%4]);
    } else if(code>=GP_RAW_AXIS)snprintf(out,size,"Axis %d %c",1+(code-GP_RAW_AXIS)/2,(code-GP_RAW_AXIS)%2?'+':'-');
    else if(code>=GP_RAW_BUTTON)snprintf(out,size,"Button %d",1+code-GP_RAW_BUTTON);
    else snprintf(out,size,"Button %d",code);
}
