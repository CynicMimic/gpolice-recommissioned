#ifndef GP_ENGINE_POLYGON_VARIANTS_H
#define GP_ENGINE_POLYGON_VARIANTS_H
#include "engine_geometry.h"

typedef struct {
    gp_engine_face face;
    int alpha_blend;
    int gouraud;
    unsigned palette_index;
} gp_engine_polygon_variant;

/* 496530/4968AC: indexed flat lighting; 497368/49777C: indexed vertex
 * lighting; 497BAC/497FD4: linked clipped edges with vertex lighting.
 * Indexed entries read original53E000/53E020, ignoring face_address. Linked
 * entries take the original EAX face. The second of each pair uses opacity.
 * Output retains original packed RGBA, including unused alpha0 on opaque
 * entries. The draw adapter forces effective alpha255 when blending is off. */
int gp_engine_decode_polygon_variant(const gp_engine_view *view,uint32_t entry,
                    uint32_t face_address,gp_engine_polygon_variant *out,
                    char *error,size_t error_size);
/* Native GPU path retains projected XY for clipping; the original decoder above
 * remains byte-for-byte compatible with the OEM oracle. */
int gp_engine_decode_polygon_variant_for_gpu(const gp_engine_view *view,uint32_t entry,
                    uint32_t face_address,gp_engine_polygon_variant *out,
                    char *error,size_t error_size);
/* All six original entries use RET0: caller hook consumes four stack bytes.
 * This adapter reads source engine records only and leaves guest registers
 * untouched. It returns zero when no native frame owns the call. */
int gp_native_polygon_variant_entry(uint32_t entry,uint32_t face_address);
#endif
