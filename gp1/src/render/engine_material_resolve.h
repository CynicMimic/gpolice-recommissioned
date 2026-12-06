#ifndef GP_ENGINE_MATERIAL_RESOLVE_H
#define GP_ENGINE_MATERIAL_RESOLVE_H

#include "engine_material_state.h"
#include "native_render.h"

/* Translate a fully known OEM state to the subset implemented by the native
 * renderer. The caller must separately resolve the OEM device binding token
 * to an owned texture and prove the draw's vertex colours are uniform when
 * flat shading is selected. No output is changed on rejection. */
int gp_engine_material_resolve(const gp_engine_material_state *state,
    int has_owned_texture, int has_keyed_texels, int uniform_vertex_colour,
    gp_render_material *out, char *error, size_t error_size);

#endif
