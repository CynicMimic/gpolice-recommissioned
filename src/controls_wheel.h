#ifndef GP_MOUSE_WHEEL_H
#define GP_MOUSE_WHEEL_H
#include <stdint.h>
struct gp_wheel_state {
    int remainder;
    uint32_t last_step;
    int has_step, release;
};
static void gp_wheel_reset(struct gp_wheel_state *s) {
    *s = (struct gp_wheel_state){0};
}
/* One full 120-unit detent requests one step. Collapse a fast burst, discard
   input during cooldown, and never carry a backlog into later idle frames.
   Unsigned subtraction tolerates GetTickCount wrapping. */
static unsigned gp_wheel_step(struct gp_wheel_state *s, int delta,
                              uint32_t now, unsigned interval) {
    int release = s->release;
    s->release = 0;
    if (s->has_step && (uint32_t)(now - s->last_step) < interval) {
        s->remainder = 0;
        return 0;
    }
    if (release || delta < -1920 || delta > 1920 || !delta) return 0;
    if ((delta > 0 && s->remainder < 0) || (delta < 0 && s->remainder > 0))
        s->remainder = 0;
    s->remainder += delta;
    if (s->remainder > -120 && s->remainder < 120) return 0;
    unsigned event = s->remainder > 0 ? 9 : 10;
    s->remainder = 0;
    s->last_step = now;
    s->has_step = s->release = 1;
    return event;
}
#endif
