#ifndef GP_SHADOW_RECEIVER_MESH_H
#define GP_SHADOW_RECEIVER_MESH_H

#include "mask.h"

/* The cache is an optimization only. A collision never changes geometry:
 * an uncached point is queried again, subject to the same hard probe budget. */
#define GP_SHADOW_RECEIVER_CACHE 8192u
#define GP_SHADOW_RECEIVER_MAX_PROBES 65536u
#define GP_SHADOW_RECEIVER_MAX_DEPTH 4u

typedef struct {
    int32_t y;
    int16_t normal[3];
} GPShadowReceiverHit;

/* Return 1 for a hit, 0 for no receiver, or -1 to abort the whole build.
 * Coordinates and returned height use native world units. The normal is Q14.
 * Downward-facing, steep, and malformed normals are treated as no receiver. */
typedef int (*GPShadowReceiverQuery)(void *context, int32_t x, int32_t z,
                                     GPShadowReceiverHit *hit);

typedef struct {
    unsigned max_depth;       /* 0..4; depth4 resolves cells to16 world units. */
    unsigned height_tolerance; /* Maximum plane disagreement, world units. */
    unsigned min_normal_y;    /* 1..16384; 8192 excludes steeper-than60deg. */
    unsigned max_probes;      /* 1..65536 actual callback invocations. */
} GPShadowReceiverOptions;

typedef struct {
    int32_t xyz[3];
    uint8_t alpha;
} GPShadowReceiverVertex;

typedef struct {
    GPShadowReceiverVertex v[3]; /* Upward winding in world XYZ. */
} GPShadowReceiverTriangle;

typedef struct {
    unsigned probes;
    unsigned cache_hits;
    unsigned accepted_cells;
    unsigned subdivided_cells;
    unsigned dropped_cells;
    unsigned empty_cells;
} GPShadowReceiverStats;

/* Scratch storage must not overlap the mask, output, or other arguments.
 * Keep this in persistent/caller-owned storage instead of a small game stack.
 * Contents are private and are initialized by every mesh build. */
typedef struct {
    uint16_t x, z;
    GPShadowReceiverHit hit;
    uint8_t used, found;
} GPShadowReceiverCachedProbe;

typedef struct {
    int64_t plane;
    int16_t normal[3];
    uint8_t alpha, available;
} GPShadowReceiverMergeCell;

typedef struct {
    GPShadowReceiverCachedProbe probes[GP_SHADOW_RECEIVER_CACHE];
    GPShadowReceiverMergeCell merge_cells[
        (GP_SHADOW_MASK_SIDE-1u)*(GP_SHADOW_MASK_SIDE-1u)];
} GPShadowReceiverScratch;

typedef enum {
    GP_SHADOW_RECEIVER_OK = 0,
    GP_SHADOW_RECEIVER_INVALID = 1,
    GP_SHADOW_RECEIVER_CAPACITY = 2,
    GP_SHADOW_RECEIVER_PROBE_BUDGET = 3,
    GP_SHADOW_RECEIVER_QUERY_FAILED = 4
} GPShadowReceiverResult;

/* Build a softly shaded grid on collision receivers. A cell is accepted only
 * when its four corners, four edge midpoints and center agree with every
 * sampled tangent plane. Inconsistent cells split into four; unresolved
 * final cells are omitted, never joined across a sampled height discontinuity.
 * Alpha is bilinearly interpolated from the supplied mask, not summed.
 * Constant-alpha root cells sharing an exactly sampled plane are merged into
 * rectangles after every original cell has been queried and validated. This
 * reduces triangles on planar interiors without weakening edge validation.
 *
 * This is sampled collision geometry, not exact clipping against visible
 * polygons: details between probes and invisible collision geometry remain
 * limitations. Adjacent subdivision levels can have coplanar T junctions.
 *
 * On every failure *count is zero, even if output storage was partly written.
 * The caller must use output only after OK. An OK empty mesh is valid.
 * Stats are optional and describe work completed before success/failure. */
GPShadowReceiverResult gp_shadow_receiver_mesh(
    const GPShadowMask *mask, const GPShadowReceiverOptions *options,
    GPShadowReceiverQuery query, void *query_context,
    GPShadowReceiverTriangle *output, size_t capacity, size_t *count,
    GPShadowReceiverScratch *scratch, GPShadowReceiverStats *stats);

#endif
