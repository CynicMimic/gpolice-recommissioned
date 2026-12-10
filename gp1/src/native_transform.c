/* Native model transform 4875B8 (Rewrite 2, stage 4 step 3, 9 December 2026;
 * docs/FRAMERATE-REWRITES.md#rewrite-2--native-model-transform).
 *
 * 4875B8 turns a shape's vertices into camera space. eax holds the shape
 * record, edx the object's Q14 basis (nine int16 b0..b8) and [53E020] the
 * 32-byte vertex records it fills. The format is the low two bits of the
 * shape's word at +2; [shape+22h] points to the vertex data.
 *
 *   format 1: three int16 (x, y, z) a vertex.
 *   format 2: three int16 counts n0..n2, then n0 x values, n1 y values and n2
 *             z values; the routine first multiplies each value by one row
 *             of the basis into three int32 products (12-byte table entries
 *             at [53E02C]), then forms each vertex from three index words,
 *             adding the indexed entries or, with bit 15 set, subtracting
 *             them.
 *   format 0 and 3: nothing is transformed.
 *
 * Each record gets X, Y and Z at +18h, +1Ah, +1Ch as the 32-bit sum shifted
 * right 14 bits arithmetically and truncated to 16 bits, 80h at +1Eh (not yet
 * projected) and 0 at +1Fh; [53E052] is the vertex count.
 *
 * This file reproduces everything the lifted routine leaves behind, so the
 * model oracle (GP_MODEL_ORACLE=4875b8) can require an exact match: the
 * records and tables; the five registers it pushes and the locals it leaves
 * in its stack frame; eax, edx and esp after `ret`; the lazy flag tuple of
 * its last compare; and the loop back-edge count that schedules the runtime's
 * thread hand-over. A call in which a hand-over falls due runs the lifted
 * routine, so other guest threads run at exactly the original points (about
 * one call in 65,536 back-edges). The arithmetic is the original's: int16 x
 * int16 products summed modulo 2^32, arithmetic shifts.
 *
 * The lifted routine re-reads its inputs from guest memory as it goes, so a
 * write that landed on an input would change later reads. When the regions
 * written (stack frame, table, records) touch the regions read, this returns
 * 0 and the lifted routine runs instead, so such input is still handled
 * exactly. GP_NATIVE_TRANSFORM=0 always runs the lifted routine. */
#include "win32hle.h"
#include "recomp_types.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int gp_native_transform_enabled(void);
int gp_native_transform_4875b8(void);
void gp_native_transform_stats(uint64_t *handled, uint64_t *fallbacks, uint64_t *handovers);

static struct { int configured, enabled; uint64_t handled, fallbacks, handovers; } nt;

int gp_native_transform_enabled(void) {
    if (!nt.configured) {
        nt.configured = 1;
        const char *v = getenv("GP_NATIVE_TRANSFORM");
        nt.enabled = !(v && !strcmp(v, "0"));
        if (!nt.enabled) fprintf(stderr, "[native-transform] off: 4875B8 runs lifted (GP_NATIVE_TRANSFORM=0)\n");
    }
    return nt.enabled;
}
void gp_native_transform_stats(uint64_t *handled, uint64_t *fallbacks, uint64_t *handovers) {
    *handled = nt.handled, *fallbacks = nt.fallbacks, *handovers = nt.handovers;
}

/* Guest memory. On a 64-bit host a VA is an offset into one block at
 * g_mem_base; on a 32-bit host g_mem_base is 0. The base is held in a local
 * (`mem` in the routine), so stores through guest pointers cannot force it to
 * be reloaded. Every guest span used below ends at or below 4 GiB (checked),
 * so stepping host pointers gives the addresses the lifted 32-bit arithmetic
 * gives. */
#define AT(va) ((uint8_t *)(mem + (uint32_t)(va)))
static inline uint16_t ld16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static inline uint32_t ld32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline void st16(uint8_t *p, uint16_t v) { memcpy(p, &v, 2); }
static inline void st32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
#define r16(va) ld16(AT(va))
#define r32(va) ld32(AT(va))
#define w16(va, v) st16(AT(va), (v))
#define w32(va, v) st32(AT(va), (v))

/* Half-open guest spans, in 64 bits so that none wraps. Empty spans meet
 * nothing. */
typedef struct { uint64_t start, end; } span;
static inline span sp(uint32_t start, uint64_t length) { return (span){ start, (uint64_t)start + length }; }
static inline int meets(span a, span b) {
    return a.start < a.end && b.start < b.end && a.start < b.end && b.start < a.end;
}
static int meets_any(span a, const span *list, int n) {
    for (int i = 0; i < n; i++) if (meets(a, list[i])) return 1;
    return 0;
}
static int beyond_4g(const span *list, int n) {
    for (int i = 0; i < n; i++) if (list[i].end > (1ull << 32)) return 1;
    return 0;
}
static int refuse(const char *why) {
    if (!nt.fallbacks++)
        fprintf(stderr, "[native-transform] 4875B8 call left to the lifted routine: %s (reported once)\n", why);
    return 0;
}

/* The lifted loops count every back-edge and, when the count reaches
 * RECOMP_YIELD_EVERY with a hand-over hook set, hand the machine to other
 * guest threads at that back-edge. True when n more back-edges would reach
 * it: the caller then leaves the call to the lifted routine. */
static int handover_due(uint32_t n) {
    return n && recomp_yield_hook && (uint64_t)g_backedges + n >= RECOMP_YIELD_EVERY;
}

static inline uint32_t q14(uint32_t sum) { return (uint16_t)((int32_t)sum >> 14); }
/* +18h X, +1Ah Y, +1Ch Z, +1Eh 80h, +1Fh 0: one 8-byte store (x86 is
 * little-endian). */
static inline void put_vertex(uint8_t *record, uint32_t x, uint32_t y, uint32_t z) {
    const uint32_t lo = q14(x) | q14(y) << 16, hi = q14(z) | 0x80u << 16;
    memcpy(record + 0x18, &lo, 4);
    memcpy(record + 0x1C, &hi, 4);
}
/* An index word's entry, negated when bit 15 is set, without a branch:
 * (e ^ m) - m is e for m = 0 and -e for m = FFFFFFFFh. */
static inline uint32_t signed_entry(uint32_t e, uint32_t m) { return (e ^ m) - m; }

int gp_native_transform_4875b8(void) {
    const uintptr_t mem = (uintptr_t)ADDR(0);
    const uint32_t shape = g_eax, basis = g_edx, entry_esp = g_esp;
    if (entry_esp < 0x3Cu) return refuse("stack pointer below the frame");
    const uint32_t frame = entry_esp - 20;                 /* ebp after the prologue */
    const span stack = { (uint64_t)entry_esp - 0x3C, entry_esp };
    const span shape_word = sp(shape + 2, 2), shape_data = sp(shape + 0x22, 4), records_ptr = sp(0x53E020, 4);
    const uint32_t format = r16(shape + 2) & 3u, data = r32(shape + 0x22), records = r32(0x53E020);

    uint32_t eax_out = data, edx_out = basis, flag_k, flag_a, flag_b, flag_cf, edges = 0;
    uint32_t local_off[12], local_val[12], local_size[12], locals = 0;   /* format 2 leaves 10 */
#define LOCAL(off, size, value) (local_off[locals] = (off), local_size[locals] = (size), local_val[locals++] = (value))

    if (format == 0 || format == 3) {
        const span reads[] = { shape_word, shape_data, records_ptr };
        if (meets_any(stack, reads, 3)) return refuse("stack frame overlaps the shape record");
        flag_k = FK_NARROW(FK_CMP, 16), flag_a = format << 16, flag_b = (format ? 2u : 1u) << 16;
        flag_cf = flag_a < flag_b;
    } else {
        const uint32_t count = r16(0x53E052);
        const span count_word = sp(0x53E052, 2), basis_span = sp(basis, 0x12), out = sp(records, 32ull * count);
        int16_t b[9];
        for (int k = 0; k < 9; k++) b[k] = (int16_t)r16(basis + 2u * (uint32_t)k);

        if (format == 1) {
            const span input = sp(data, 6ull * count);
            const span reads[] = { shape_word, shape_data, records_ptr, count_word, basis_span, input, out };
            if (meets_any(stack, reads, 7)) return refuse("stack frame overlaps an input or the records");
            const span record_reads[] = { count_word, basis_span, input };
            if (meets_any(out, record_reads, 3)) return refuse("vertex records overlap an input");
            if (beyond_4g(reads, 7)) return refuse("a span passes 4 GiB");
            if (handover_due(count)) { nt.handovers++; return 0; }
            const uint8_t *v = AT(data);
            uint8_t *r = AT(records);
            uint32_t last_z_partial = 0;
            int32_t last_z = 0;
            for (uint32_t i = 0; i < count; i++, v += 6, r += 32) {
                const int32_t x = (int16_t)ld16(v), y = (int16_t)ld16(v + 2), z = (int16_t)ld16(v + 4);
                const uint32_t sx = (uint32_t)(y * b[3]) + (uint32_t)(x * b[0]) + (uint32_t)(z * b[6]);
                const uint32_t sy = (uint32_t)(y * b[4]) + (uint32_t)(x * b[1]) + (uint32_t)(z * b[7]);
                const uint32_t z_partial = (uint32_t)(y * b[5]) + (uint32_t)(x * b[2]);
                put_vertex(r, sx, sy, z_partial + (uint32_t)(z * b[8]));
                last_z_partial = z_partial, last_z = z;
            }
            if (count) LOCAL(0x28, 4, (uint32_t)last_z), LOCAL(0x24, 4, last_z_partial);
            eax_out = data + 6u * count;
            edges = count;
        } else {
            const uint16_t raw[3] = { r16(data), r16(data + 2), r16(data + 4) };
            uint32_t n[3];
            for (int k = 0; k < 3; k++) n[k] = (int16_t)raw[k] > 0 ? (uint32_t)(int16_t)raw[k] : 0u;
            const uint32_t entries = n[0] + n[1] + n[2], table = r32(0x53E02C);
            const uint32_t indexes = data + 6 + 2 * entries;
            const span table_span = sp(table, 12ull * entries), table_ptr = sp(0x53E02C, 4);
            const span values = sp(data, 6ull + 2ull * entries), index_span = sp(indexes, 6ull * count);
            /* Index words select entries 0..7FFFh of each axis. Bound the
             * entries read; count them exactly only if the bound overlaps. */
            span table_reads = sp(table, 12ull * (n[0] + n[1]) + 12ull * 0x8000);
            const span stack_reads[] = { shape_word, shape_data, records_ptr, table_ptr, count_word, basis_span,
                                         values, index_span, table_span, out };
            const span table_inputs[] = { values, index_span, basis_span, count_word };
            const span record_inputs[] = { index_span, count_word };
            if (meets(stack, table_reads) || meets(out, table_reads)) {
                uint32_t top[3] = { 0, 0, 0 };
                for (uint32_t i = 0; i < count; i++)
                    for (int k = 0; k < 3; k++) {
                        const uint32_t e = (r16(indexes + 6 * i + 2 * (uint32_t)k) & 0x7FFFu) + 1;
                        if (e > top[k]) top[k] = e;
                    }
                const uint64_t base[3] = { 0, n[0], (uint64_t)n[0] + n[1] };
                uint64_t end = 0;
                for (int k = 0; k < 3; k++) if (top[k] && base[k] + top[k] > end) end = base[k] + top[k];
                table_reads = sp(table, 12ull * end);
            }
            if (meets_any(stack, stack_reads, 10) || meets(stack, table_reads))
                return refuse("stack frame overlaps an input, the table or the records");
            if (meets_any(table_span, table_inputs, 4)) return refuse("product table overlaps an input");
            if (meets_any(out, record_inputs, 2) || meets(out, table_reads))
                return refuse("vertex records overlap an input or the product table");
            const span all[] = { values, index_span, table_span, table_reads, out, basis_span };
            if (beyond_4g(all, 6)) return refuse("a span passes 4 GiB");
            if (handover_due(entries + count)) { nt.handovers++; return 0; }

            uint8_t *t = AT(table);
            const uint8_t *v = AT(data + 6);
            for (int axis = 0; axis < 3; axis++) {
                const int32_t c0 = b[3 * axis], c1 = b[3 * axis + 1], c2 = b[3 * axis + 2];
                for (uint32_t i = 0; i < n[axis]; i++, t += 12, v += 2) {
                    const int32_t value = (int16_t)ld16(v);
                    st32(t, (uint32_t)(value * c0)), st32(t + 4, (uint32_t)(value * c1)), st32(t + 8, (uint32_t)(value * c2));
                }
            }
            const uint32_t axis_table[3] = { table, table + 12 * n[0], table + 12 * (n[0] + n[1]) };
            const uint8_t *tx = AT(axis_table[0]), *ty = AT(axis_table[1]), *tz = AT(axis_table[2]);
            uint8_t *r = AT(records);
            uint32_t last_y = 0;
            for (uint32_t i = 0; i < count; i++, v += 6, r += 32) {
                const uint32_t ix = ld16(v), iy = ld16(v + 2), iz = ld16(v + 4);
                const uint8_t *ex = tx + 12 * (ix & 0x7FFFu), *ey = ty + 12 * (iy & 0x7FFFu), *ez = tz + 12 * (iz & 0x7FFFu);
                const uint32_t mx = 0u - (ix >> 15), my = 0u - (iy >> 15), mz = 0u - (iz >> 15);
                const uint32_t sx = signed_entry(ld32(ex), mx) + signed_entry(ld32(ey), my) + signed_entry(ld32(ez), mz);
                const uint32_t sy = signed_entry(ld32(ex + 4), mx) + signed_entry(ld32(ey + 4), my) + signed_entry(ld32(ez + 4), mz);
                const uint32_t sz = signed_entry(ld32(ex + 8), mx) + signed_entry(ld32(ey + 8), my) + signed_entry(ld32(ez + 8), mz);
                put_vertex(r, sx, sy, sz);
                last_y = sy;
            }
            LOCAL(0x0C, 2, raw[0]), LOCAL(0x04, 2, raw[1]), LOCAL(0x08, 2, raw[2]);
            LOCAL(0x18, 4, table), LOCAL(0x1C, 4, axis_table[1]), LOCAL(0x20, 4, axis_table[2]);
            LOCAL(0x24, 4, n[2]), LOCAL(0x28, 4, (uint32_t)(int32_t)(int16_t)raw[2]);
            LOCAL(0x10, 4, count);
            if (count) LOCAL(0x14, 4, last_y);
            eax_out = data + 6 + 2 * entries + 6 * count;
            edx_out = count;
            edges = entries + count;
        }
        flag_k = FK_CMP, flag_a = count, flag_b = count, flag_cf = 0;
    }
#undef LOCAL

    /* push ebx, ecx, esi, edi, ebp, then the locals' final values. */
    w32(entry_esp - 4, g_ebx), w32(entry_esp - 8, g_ecx), w32(entry_esp - 12, g_esi);
    w32(entry_esp - 16, g_edi), w32(entry_esp - 20, g_ebp);
    for (uint32_t i = 0; i < locals; i++) {
        if (local_size[i] == 2) w16(frame - local_off[i], (uint16_t)local_val[i]);
        else w32(frame - local_off[i], local_val[i]);
    }
    /* ebx, ecx, esi, edi and ebp are popped back unchanged; ret pops the
     * return address. */
    g_eax = eax_out, g_edx = edx_out, g_esp = entry_esp + 4;
    g_backedges += edges;   /* no hand-over falls due: checked above */
    g_flag_k = flag_k, g_flag_a = flag_a, g_flag_b = flag_b, g_flag_cf = flag_cf;
    nt.handled++;
    return 1;
}
