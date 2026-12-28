#ifndef GP_FORCE_FEEDBACK_H
#define GP_FORCE_FEEDBACK_H
#include <stdint.h>
struct SDL_mutex;
uint32_t gp_force_active(void);
uint32_t gp_force_random(void);
void gp_force_flight(struct SDL_mutex *mutex);
void gp_force_pause(void);
#endif
