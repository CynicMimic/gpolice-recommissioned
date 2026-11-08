/* Public guest COM calls plus the production mixer, using synthetic PCM only.
 * SDL's dummy device is paused during deterministic checks and then runs its
 * actual callback for the final asynchronous completion check. */
#include "host.h"
#include "win32hle.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
static int event_refs;
static void *tracked_retain(uint32_t h) { void *p = hle_event_retain(h); if (p) event_refs++; return p; }
static void tracked_release(void *p) { if (p) { assert(event_refs > 0); event_refs--; } hle_event_release(p); }
static void paused_device(SDL_AudioDeviceID d, int pause) { (void)pause; SDL_PauseAudioDevice(d, 1); }
#define hle_event_retain tracked_retain
#define hle_event_release tracked_release
#define SDL_PauseAudioDevice paused_device
#include "../third_party/pcrecomp/runtime/win32hle/dsound.c"
#undef hle_event_retain
#undef hle_event_release
#undef SDL_PauseAudioDevice
const recomp_dispatch_entry_t recomp_dispatch_table[] = {{0, NULL}};
const uint32_t recomp_dispatch_count = 0;
static uint32_t scratch, guid, desc, wfx, positions;
static uint32_t call(uint32_t fn, int n, ...) {
    uint32_t args[12]; assert(n <= 12); va_list v; va_start(v, n);
    for (int i = 0; i < n; i++) args[i] = va_arg(v, uint32_t);
    va_end(v); return hle_call_guest(fn, (uint32_t)n, args);
}
static uint32_t method(uint32_t o, int slot) { return MEM32(MEM32(o) + slot * 4); }
static uint32_t event(void) { return call(hle_resolve("CreateEventA"), 4, 0u, 0u, 0u, 0u); }
static int signaled(uint32_t h) { uint32_t r = call(hle_resolve("WaitForSingleObject"), 2, h, 0u); assert(r == 0 || r == 258); return r == 0; }
static void close_event(uint32_t h) { assert(call(hle_resolve("CloseHandle"), 1, h)); }
static uint32_t query(uint32_t obj, const uint8_t iid[16], uint32_t expected) {
    memcpy(hle_ptr(guid), iid, 16); MEM32(scratch) = 0x12345678;
    assert(call(method(obj, 0), 3, obj, guid, scratch) == expected);
    if (expected) assert(MEM32(scratch) == 0);
    return MEM32(scratch);
}
static uint32_t release(uint32_t o) { return call(method(o, 2), 1, o); }
static uint32_t make_buffer(uint32_t ds, uint32_t flags) {
    memset(hle_ptr(desc), 0, 24); MEM32(desc) = 20; MEM32(desc + 4) = flags;
    MEM32(desc + 8) = 64; MEM32(desc + 16) = wfx;
    assert(!call(method(ds, 3), 4, ds, desc, scratch, 0u));
    return MEM32(scratch);
}
static uint32_t set_positions(uint32_t notify, int count, const uint32_t *offsets, const uint32_t *events) {
    for (int i = 0; i < count; i++) { MEM32(positions + i * 8) = offsets[i]; MEM32(positions + i * 8 + 4) = events[i]; }
    return call(method(notify, 3), 3, notify, (uint32_t)count, count ? positions : 0u);
}
static void play(uint32_t b, int looping) { assert(!call(method(b, 12), 4, b, 0u, 0u, (uint32_t)looping)); }
static void stop(uint32_t b) { assert(!call(method(b, 18), 1, b)); }
static void seek(uint32_t b, uint32_t at) { assert(!call(method(b, 13), 2, b, at)); }
static uint32_t cursor(uint32_t b) { assert(!call(method(b, 4), 3, b, scratch, 0u)); return MEM32(scratch); }
static void render(int frames) { int16_t pcm[2048]; assert(frames <= 1024); memset(pcm, 0, sizeof pcm); mix(NULL, (Uint8 *)pcm, frames * 4); assert(pcm[0] > 900 && pcm[1] < -900); }
int main(void) {
    assert(!SDL_setenv("SDL_AUDIODRIVER", "dummy", 1)); assert(!SDL_setenv("SDL_VIDEODRIVER", "dummy", 1));
    recomp_host_init(); scratch = hle_va(hle_alloc(128)); guid = scratch + 16; desc = scratch + 32; wfx = scratch + 64;
    positions = hle_va(hle_alloc(128)); MEM16(wfx) = 1; MEM16(wfx + 2) = 2; MEM32(wfx + 4) = 44100;
    MEM32(wfx + 8) = 176400; MEM16(wfx + 12) = 4; MEM16(wfx + 14) = 16;
    assert(!call(hle_resolve("DirectSoundCreate"), 3, 0u, scratch, 0u)); uint32_t ds = MEM32(scratch);
    assert(g_dev && !strcmp(SDL_GetCurrentAudioDriver(), "dummy"));
    assert(query(ds, iid_unknown, 0) == ds); assert(release(ds) == 1);
    query(ds, iid_notify, DSERR_NOINTERFACE);
    uint8_t unknown[16] = {7}; query(ds, unknown, DSERR_NOINTERFACE);
    uint32_t plain = make_buffer(ds, 0); query(plain, iid_notify, DSERR_NOINTERFACE); assert(!release(plain));
    uint32_t primary = make_buffer(ds, DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRLPOSITIONNOTIFY);
    query(primary, iid_notify, DSERR_NOINTERFACE); assert(!release(primary));
    uint32_t b = make_buffer(ds, DSBCAPS_CTRLPOSITIONNOTIFY), slot = SLOT(b);
    uint32_t n = query(b, iid_notify, 0); assert(n && n != b && MEM32(n) != MEM32(b));
    assert(method(n, 3) == hle_resolve("IDirectSoundNotify::SetNotificationPositions"));
    assert(query(n, iid_unknown, 0) == b); assert(release(b) == 1);
    assert(query(n, iid_notify, 0) == n); assert(release(n) == 1);
    query(n, unknown, DSERR_NOINTERFACE); query(b, iid_ds, DSERR_NOINTERFACE);
    /* Fill through the actual buffer Lock ABI; retain exact stereo output. */
    assert(!call(method(b, 11), 8, b, 0u, 64u, scratch, scratch + 4, scratch + 8, scratch + 12, 0u));
    assert(MEM32(scratch + 4) == 64); int16_t *pcm = hle_ptr(MEM32(scratch));
    for (int i = 0; i < 16; i++) pcm[i * 2] = 1000, pcm[i * 2 + 1] = -1000;
    assert(!call(method(b, 19), 5, b, MEM32(scratch), 64u, 0u, 0u));
    uint32_t e[5], offsets[] = {0, 15, 31, 63, DSBPN_OFFSETSTOP};
    for (int i = 0; i < 5; i++) e[i] = event();
    assert(!set_positions(n, 5, offsets, e) && event_refs == 5);
    assert(!release(n) && event_refs == 5);
    assert(query(b, iid_notify, 0) == n);
    /* Real original call shape is Notify slot3(this, 2, array), not GetCaps. */
    uint32_t original_offsets[] = {31, 63};
    assert(!set_positions(n, 2, original_offsets, e) && event_refs == 2);
    assert(!set_positions(n, 5, offsets, e) && event_refs == 5);
    uint32_t bad[] = {64}, unsorted[] = {31, 15}, invalid[] = {0xdead};
    assert(set_positions(n, 1, bad, e) == DSERR_INVALIDPARAM && event_refs == 5);
    assert(set_positions(n, 2, unsorted, e) == DSERR_INVALIDPARAM && event_refs == 5);
    assert(set_positions(n, 1, offsets, invalid) == DSERR_INVALIDPARAM && event_refs == 5);
    assert(call(method(n, 3), 3, n, 1u, 0u) == DSERR_INVALIDPARAM);
    play(b, 0); assert(set_positions(n, 0, NULL, NULL) == DSERR_BUFFERPLAYING);
    render(1); assert(signaled(e[0]) && !signaled(e[1]) && cursor(b) == 4);
    render(3); assert(signaled(e[1]) && !signaled(e[0]) && !signaled(e[2]) && cursor(b) == 16);
    render(4); assert(signaled(e[2]) && !signaled(e[3]) && cursor(b) == 32);
    render(8); assert(signaled(e[3]) && signaled(e[4]) && cursor(b) == 0);
    assert(!call(method(b, 9), 2, b, scratch) && MEM32(scratch) == 0);
    { uint8_t silence[16]; mix(NULL, silence, sizeof silence); assert(!signaled(e[4])); }
    /* Looping wrap, exact byte offsets (including last byte), explicit stop. */
    seek(b, 60); play(b, 1); render(2); assert(cursor(b) == 4 && signaled(e[3]) && signaled(e[0]) && !signaled(e[4]));
    stop(b); assert(signaled(e[4]) && cursor(b) == 4); stop(b); assert(signaled(e[4]));
    /* Fractional source steps cannot repeat a boundary notification. */
    assert(!call(method(b, 17), 2, b, 22050u)); seek(b, 0); play(b, 0);
    render(1); assert(signaled(e[0])); render(1); assert(!signaled(e[0]) && cursor(b) == 4); stop(b); assert(signaled(e[4]));
    assert(!call(method(b, 17), 2, b, 88200u)); seek(b, 8); play(b, 0); render(1); assert(signaled(e[1]) && cursor(b) == 16); stop(b); assert(signaled(e[4]));
    assert(!call(method(b, 17), 2, b, 44100u));
    /* Duplicates share sample memory but not notification registrations. */
    assert(!call(method(ds, 5), 3, ds, b, scratch)); uint32_t dup = MEM32(scratch);
    uint32_t dn = query(dup, iid_notify, 0); play(dup, 0); render(16);
    for (int i = 0; i < 5; i++) assert(!signaled(e[i]));
    assert(!release(dn)); assert(!release(dup)); assert(event_refs == 5);
    /* Handle reuse must never redirect a notification to the new event. */
    uint32_t old = event(), off0[] = {0}; assert(!set_positions(n, 1, off0, &old)); assert(event_refs == 1);
    close_event(old); uint32_t reused = event(); assert(reused == old);
    seek(b, 0); play(b, 0); render(1); assert(!signaled(reused)); stop(b);
    assert(!set_positions(n, 0, NULL, NULL) && event_refs == 0); close_event(reused);
    /* Notify keeps the buffer alive after its interface is released. The
     * canonical IUnknown is still the buffer interface when queried back. */
    assert(!release(b)); assert(g_buf[slot] && query(n, iid_unknown, 0) == b);
    assert(!release(b) && g_buf[slot]);
    uint32_t final_offset[] = {DSBPN_OFFSETSTOP}; assert(!set_positions(n, 1, final_offset, &e[4]));
    assert(query(n, iid_buffer, 0) == b); seek(b, 0); play(b, 0);
    SDL_PauseAudioDevice(g_dev, 0);
    uint32_t result = call(hle_resolve("WaitForSingleObject"), 2, e[4], 2000u);
    SDL_PauseAudioDevice(g_dev, 1); assert(result == 0 && cursor(b) == 0);
    assert(!release(b) && g_buf[slot]); assert(!release(n) && !g_buf[slot] && !event_refs);
    for (int i = 0; i < 5; i++) close_event(e[i]); assert(!release(ds));
    SDL_CloseAudioDevice(g_dev); SDL_QuitSubSystem(SDL_INIT_AUDIO);
    puts("dsound notify: exact COM interface/lifetime, retained events, position/loop/stop notifications, duplicate isolation, stereo PCM and real SDL dummy callback passed");
}
