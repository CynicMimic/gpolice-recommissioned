#ifndef GP_MOUSE_RELATIVE_H
#define GP_MOUSE_RELATIVE_H
#include <stdint.h>
/* At 100%, one count = 0.15 degrees. Carry fractions so small motions and
   different event grouping produce the same displacement. No position limit. */
static int gp_mouse_angle(int delta, unsigned sensitivity, int64_t *remainder) {
    int64_t value = *remainder + (int64_t)delta * sensitivity * 65536;
    int whole = (int)(value / 240000);
    *remainder = value % 240000;
    return whole;
}
static int gp_mouse_pitch(int pitch, int step, int64_t *remainder) {
    int result = pitch + step;
    if (result > 16000) { *remainder = 0; return 16000; }
    if (result < -16000) { *remainder = 0; return -16000; }
    return result;
}
#endif
