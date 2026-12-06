/* Captured by executing the original PAL GAMEGYRO and resident Q12 trig.
 * Each row is command, bank, lateral, vertical after the listed call. */
#include "controls_strafe_math.h"
#include <assert.h>
#include <stdio.h>

struct point { int tick, command, bank, side, up; };

static void check(const struct point *expected, size_t count, int thrust,
                  int16_t turn_bank, int after_right, int direction) {
    int command = 0;
    int32_t local[3] = {0};
    for (int i = 0; i < after_right; ++i) gp_strafe_tick(&command, 1, thrust, turn_bank, local);
    size_t row = 0;
    for (int tick = 1; row < count; ++tick) {
        gp_strafe_tick(&command, direction, thrust, turn_bank, local);
        if (expected[row].tick != tick) continue;
        const struct point p = expected[row++];
        assert(command == p.command && gp_strafe_bank(command) == p.bank);
        assert(local[0] == p.side && local[1] == p.up && local[2] == 0);
    }
}

int main(void) {
    const struct point right_idle[] = {
        {1, -20, -153, 20, 3},
        {2, -40, -307, 40, 14},
        {5, -100, -769, 271, 91},
        {10, -200, -1539, 991, 366},
        {15, -300, -2308, 2075, 821},
        {20, -400, -3078, 3470, 1451},
        {25, -400, -3078, 4785, 1451},
        {32, -400, -3078, 4785, 1451},
        {40, -400, -3078, 4785, 1451},
        {60, -400, -3078, 4785, 1451},
        {80, -400, -3078, 4785, 1451},
    };
    check(right_idle, sizeof right_idle / sizeof *right_idle, 0, 0, 0, 1);
    const struct point left_idle[] = {
        {1, 20, 153, -20, 3},
        {2, 40, 307, -40, 14},
        {5, 100, 769, -271, 91},
        {10, 200, 1539, -991, 366},
        {15, 300, 2308, -2075, 821},
        {20, 400, 3078, -3470, 1451},
        {25, 400, 3078, -4785, 1451},
        {32, 400, 3078, -4785, 1451},
        {40, 400, 3078, -4785, 1451},
        {60, 400, 3078, -4785, 1451},
        {80, 400, 3078, -4785, 1451},
    };
    check(left_idle, sizeof left_idle / sizeof *left_idle, 0, 0, 0, -1);
    const struct point release_after_right[] = {
        {1, -380, -2924, 4564, 1308},
        {5, -307, -2362, 3738, 857},
        {10, -235, -1808, 2892, 506},
        {20, -137, -1054, 1703, 170},
        {30, -78, -600, 972, 55},
        {40, -43, -330, 535, 16},
        {60, -11, -84, 136, 1},
        {80, 0, 0, 49, 0},
        {100, 0, 0, 0, 0},
        {120, 0, 0, 0, 0},
        {160, 0, 0, 0, 0},
    };
    check(release_after_right, sizeof release_after_right / sizeof *release_after_right, 0, 0, 80, 0);
    const struct point reverse_after_right[] = {
        {1, -380, -2924, 4564, 1308},
        {5, -300, -2308, 3657, 821},
        {10, -200, -1539, 2473, 366},
        {20, 0, 0, 1076, 3},
        {30, 200, 1539, -200, 366},
        {40, 400, 3078, -2894, 1451},
        {60, 400, 3078, -4785, 1451},
        {80, 400, 3078, -4785, 1451},
    };
    check(reverse_after_right, sizeof reverse_after_right / sizeof *reverse_after_right, 0, 0, 80, -1);
    const struct point right_with_thrust[] = {
        {1, -20, -153, 20, 3},
        {2, -40, -307, 58, 14},
        {5, -100, -769, 256, 91},
        {10, -200, -1539, 776, 366},
        {15, -300, -2308, 1434, 821},
        {20, -400, -3078, 2161, 1451},
        {25, -400, -3078, 2668, 1451},
        {32, -400, -3078, 2993, 1451},
        {40, -400, -3078, 3131, 1451},
        {60, -400, -3078, 3199, 1451},
        {80, -400, -3078, 3200, 1451},
    };
    check(right_with_thrust, sizeof right_with_thrust / sizeof *right_with_thrust, 1, 0, 0, 1);
    const struct point right_with_native_bank_3078[] = {
        {1, -20, -153, -20, 20},
        {2, -40, -307, -40, 60},
        {5, -100, -769, -271, 273},
        {10, -200, -1539, -991, 366},
        {15, -300, -2308, -2075, 275},
        {20, -400, -3078, -3470, 0},
        {25, -400, -3078, -4842, 0},
        {32, -400, -3078, -5000, 0},
        {40, -400, -3078, -5000, 0},
        {60, -400, -3078, -5000, 0},
        {80, -400, -3078, -5000, 0},
    };
    check(right_with_native_bank_3078, sizeof right_with_native_bank_3078 / sizeof *right_with_native_bank_3078, 0, 3078, 0, 1);
    puts("PASS: PAL MIPS slide response, left/right, neutral, reversal, thrust and native bank");
}
