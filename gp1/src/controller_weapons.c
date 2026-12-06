#include "controller_weapons.h"
#include "input_host.h"
#include "win32hle.h"

enum {
    WEAPON_COUNT = 17,
    OEM_FIRE = 0x10,
    OEM_CYCLE_LOWER = 0x8000,
    OEM_CYCLE_HIGHER = 0x10000,
};

static int secondary;
static int target = -1;
static int pending_fire;
static uint32_t requested_at;
static int release_cycle;

/* OEM 446732 reads this selector. 44835D/448437 skip zero inventory
 * entries when cycling. Negative counts are selectable in the original. */
static int available(int slot) {
    return MEM32(0x531274 + slot * 4) != 0;
}

static int cycle_secondary(int after, int direction) {
    const int count = WEAPON_COUNT - 1;
    const int start = after ? after - 1 : (direction > 0 ? count - 1 : 0);
    for (int step = 0; step < count; ++step) {
        int slot = 1 + (start + direction * (step + 1) + count) % count;
        if (available(slot)) return slot;
    }
    return 0;
}

/* Use original input events so HUD, sound, targeting and ammo stay in
 * the OEM selection/fire path. Choose the direction with fewer live slots. */
static uint32_t cycle_toward(int current, int wanted) {
    int higher = 0;
    int lower = 0;
    for (int slot = (current + 1) % WEAPON_COUNT; slot != wanted;
         slot = (slot + 1) % WEAPON_COUNT)
        higher += available(slot);
    for (int slot = (current + WEAPON_COUNT - 1) % WEAPON_COUNT; slot != wanted;
         slot = (slot + WEAPON_COUNT - 1) % WEAPON_COUNT)
        lower += available(slot);
    return higher <= lower ? OEM_CYCLE_HIGHER : OEM_CYCLE_LOWER;
}

uint32_t gp_woj_weapon_actions(uint32_t pad, int flight) {
    if (!flight || !(pad & GP_PAD_WOJ_ACTIVE)) {
        secondary = 0;
        target = -1;
        pending_fire = release_cycle = 0;
        return 0;
    }
    int current = MEM8(0x531322);
    if (current >= WEAPON_COUNT) {
        target = -1;
        pending_fire = release_cycle = 0;
        return 0;
    }
    /* Follow a wheel or keyboard selection after a pad request finishes. */
    if (target < 0 && current > 0 && available(current)) secondary = current;
    int firing = pad & (GP_PAD_PRIMARY_FIRE | GP_PAD_SECONDARY_FIRE);
    int requested = -1;
    int cycle = !!(pad & GP_PAD_CYCLE_SECONDARY) - !!(pad & GP_PAD_PREV_SECONDARY);
    if (cycle) {
        secondary = cycle_secondary(secondary, cycle);
        if (secondary) requested = secondary;
    }
    if (firing & GP_PAD_SECONDARY_FIRE) {
        if (!secondary || !available(secondary)) secondary = cycle_secondary(secondary, 1);
        if (secondary) requested = secondary;
        else if (firing & GP_PAD_PRIMARY_FIRE) requested = 0;
    } else if ((firing & GP_PAD_PRIMARY_FIRE) && requested < 0) {
        requested = 0;
    }
    uint32_t now = hle_ticks_ms();
    if (requested >= 0 && available(requested)) {
        target = requested;
        pending_fire = firing != 0 && (!cycle || (firing & GP_PAD_SECONDARY_FIRE));
        requested_at = now;
    }
    /* A short press can finish after selection, but never fire a stale tap
     * after a blocked transition, lost device or empty loadout. */
    if (target < 0 || !available(target) || now - requested_at > 500) {
        target = -1;
        pending_fire = release_cycle = 0;
        return 0;
    }
    if (current == target) {
        target = -1;
        release_cycle = 0;
        uint32_t action = pending_fire ? OEM_FIRE : 0;
        pending_fire = 0;
        return action;
    }
    release_cycle = !release_cycle;
    return release_cycle ? cycle_toward(current, target) : 0;
}
