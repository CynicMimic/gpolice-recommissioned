/* Checked guest reads (hle_vm_read) after the pinned-reservation fast path
 * (3 December 2026) must accept, reject and copy exactly like the former
 * locked table scan. The test includes the runtime so its tables are visible.
 * Build: cc -O2 -std=gnu11 -I third_party/pcrecomp/runtime/recomp32
 *        tests/guest_mem_pinned_reads.c -lpthread (add -m32 for HLE_FLAT). */
#include "../third_party/pcrecomp/runtime/win32hle/guest_mem.c"
#include <stdarg.h>
ptrdiff_t g_mem_base;
void hle_fatal(const char *f, ...) { va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a); abort(); }
static uint64_t state = 88172645463325252ull;
static uint64_t rnd(void) { state ^= state << 13; state ^= state >> 7; state ^= state << 17; return state; }
#ifdef HLE_FLAT
static int reference(uint32_t va, void *out, size_t size) {
    if (!size) return 1;
    if (!va || !out || (uint64_t)va + size > UINT64_C(0x100000000)) return 0;
    int ok = 0; size_t at = flat_lower(va);
    if (at == flat_count || flat_ranges[at].start != va) { if (!at) return 0; --at; }
    size_t offset = (uintptr_t)va - flat_ranges[at].start;
    if (offset <= flat_ranges[at].size && size <= flat_ranges[at].size - offset) { memcpy(out, (const void *)(uintptr_t)va, size); ok = 1; }
    return ok;
}
static uint32_t pick(void) { if (!flat_count) return 0; size_t i = rnd() % flat_count; return (uint32_t)(flat_ranges[i].start + rnd() % (flat_ranges[i].size + 64)) - (uint32_t)(rnd() % 64); }
#else
static int reference(uint32_t va, void *out, size_t size) {
    if (!size) return 1;
    if (!out || size > SPAN - (uint64_t)va) return 0;
    uint64_t end = (uint64_t)va + size;
    for (int i = 0; i < g_nrng; i++) { if (va < g_rng[i].lo) break; if (va >= g_rng[i].lo && end <= g_rng[i].hi) { memcpy(out, host(va), size); return 1; } }
    return 0;
}
static uint32_t pick(void) { if (!g_nrng) return 0; int i = (int)(rnd() % g_nrng); return (uint32_t)(g_rng[i].lo + rnd() % (g_rng[i].hi - g_rng[i].lo + 0x20000)) - (uint32_t)(rnd() % 0x20000); }
#endif
int main(void) {
    hle_mem_init();
    /* A fixed "image" like the PE loader's, pinned. */
    uint32_t image = hle_vm_reserve(0x00400000u, 0x00412000u);
    if (!image) { puts("image reserve failed"); return 1; }
    hle_vm_pin(image, 0x00412000u);
    void *heap[4096] = {0}; uint32_t vm[256] = {0}, vmsize[256] = {0};
    unsigned long checks = 0, accepted = 0, refused_release = 0;
    static uint8_t a[0x30000], b[0x30000];
    for (int step = 0; step < 400000; step++) {
        unsigned op = rnd() % 16;
        if (op < 4) { int i = rnd() % 4096; if (heap[i]) { hle_heap_free(heap[i]); heap[i] = 0; } else heap[i] = hle_heap_alloc((uint32_t)(rnd() % 3 ? rnd() % 4000 + 1 : rnd() % 200000 + 1), rnd() & 1); }
        else if (op < 5) { int i = rnd() % 256; if (vm[i]) { hle_vm_release(vm[i], vmsize[i]); vm[i] = 0; } else { vmsize[i] = (uint32_t)(rnd() % 0x80000 + 1); vm[i] = hle_vm_reserve(0, vmsize[i]); } }
        else if (op < 6 && step % 1000 == 5) { hle_vm_release(image, 0x00412000u); refused_release++; }
        else {
            uint32_t va = rnd() % 5 == 0 ? (uint32_t)rnd() : rnd() % 3 == 0 ? image + (uint32_t)(rnd() % 0x413000) - 0x800 : pick();
            size_t size = rnd() % 7 == 0 ? rnd() % 0x30000 : rnd() % 300;
            memset(a, 0xA5, sizeof a); memset(b, 0xA5, sizeof b);
            int x = hle_vm_read(va, a, size), y = reference(va, b, size);
            checks++; accepted += x;
            if (x != y || memcmp(a, b, size)) { printf("MISMATCH va=%08x size=%zu new=%d ref=%d\n", va, size, x, y); return 1; }
        }
    }
    /* The image must still be readable after refused releases. */
    uint8_t probe[16]; if (!hle_vm_read(image + 0x100, probe, 16)) { puts("pinned image lost"); return 1; }
    printf("%s: %lu reads compared, %lu accepted, %lu refused image releases, identical\n", sizeof(void *) == 8 ? "x86-64 based" : "i686 flat", checks, accepted, refused_release);
    return 0;
}
