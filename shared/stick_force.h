#ifndef GP_STICK_FORCE_H
#define GP_STICK_FORCE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Magnitudes and gain use the DirectInput nominal range (0..10000), angles
 * are clockwise hundredths of a degree, and timing is in microseconds. */
enum StickWave { STICK_CONSTANT, STICK_SINE, STICK_SQUARE, STICK_SAW_DOWN, STICK_SPRING };
typedef struct {
    enum StickWave wave;
    uint32_t duration, period, attack, fade;
    int32_t direction, magnitude, offset, phase, gain, attack_level, fade_level;
} StickForce;
enum { STICK_SLOTS = 9 };

/* One selected device. Calls are serialized by the input host. */
int stick_open(const char *path, unsigned vendor, unsigned product, unsigned strength);
int stick_connected(void);
void stick_close(void);
int stick_play(unsigned slot, const StickForce *force, uint32_t now, int update);
int stick_playing(unsigned slot, uint32_t now);
void stick_stop(unsigned slot);
void stick_refresh(uint32_t now);

#ifdef __cplusplus
}
#endif
#endif
