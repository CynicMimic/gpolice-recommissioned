#ifndef GP_BINDINGS_H
#define GP_BINDINGS_H
#include "config.h"
#include <stdint.h>

enum gp_action {
#define FLIGHT(id,label,key,pad) GP_##id,
#define MENU(id,label,pad,keyscan) GP_##id,
#define DEBUG_ACTION(id,label,scan) GP_##id,
#include "binding_actions.inc"
#undef FLIGHT
#undef MENU
#undef DEBUG_ACTION
    GP_ACTION_COUNT
};
typedef struct { const char *name, *label, *keyboard; int pad, scan; } GPAction;
extern const GPAction gp_actions[GP_ACTION_COUNT];
enum { GP_MOUSE_MAX=259, GP_PAD_AXIS=64, GP_RAW_BUTTON=256, GP_RAW_AXIS=512,
       GP_RAW_HAT=1024, GP_PAD_MAX=2047 };
/* Values 1..8 and wheel up/down 9/10 match existing native profiles.
 * 11/12 are horizontal wheel. Higher buttons follow in physical order. */
static inline int gp_mouse_code(unsigned button) {
    return button==2?3:button==3?2:button>8?(int)button+4:(int)button;
}
void gp_mouse_label(int code,char *out,size_t size);
void gp_pad_label(int code,char *out,size_t size);
typedef struct { char id[64],name[128]; int instance; } GPPadDevice;
int gp_pad_devices(GPPadDevice *out,int size);
int gp_pad_preview_instance(void);
int gp_pad_preview(const char *id);
void gp_pad_end_preview(void);
void gp_binding_capture_begin(int pad);
int gp_binding_capture_read(int *keyboard,int *mouse,int *pad);
void gp_binding_capture_end(void);
void gp_input_debug_keys(uint8_t keys[256],int menu);
const char *gp_binding_hint(enum gp_action action);
int gp_input_bloom_down(void);
int gp_sdl_scancode(int original);
#endif
