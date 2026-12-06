#include "engine_material_resolve.h"
#include <stdio.h>

static int fail(char *error, size_t size, const char *why){
    if(error && size)snprintf(error,size,"%s",why);
    return 0;
}

int gp_engine_material_resolve(const gp_engine_material_state *state,
    int has_owned_texture, int has_keyed_texels, int uniform_vertex_colour,
    gp_render_material *out, char *error, size_t error_size){
    if(!state || !out)return fail(error,error_size,"Missing material state or destination");
    const uint32_t needed=GP_MS_TEXTURE|GP_MS_Z_TEST|GP_MS_Z_WRITE|
        GP_MS_SRC_BLEND|GP_MS_DST_BLEND|GP_MS_ALPHA|GP_MS_STIPPLE|
        GP_MS_COLOR_KEY|GP_MS_SHADE;
    if((state->known&needed)!=needed)
        return fail(error,error_size,"Inherited original material state is unknown");
    if(state->alpha_state_id!=27 && state->alpha_state_id!=33)
        return fail(error,error_size,"Unknown original alpha device mode");
    if(state->z_test>1 || state->z_write>1 || state->alpha_enabled>1 ||
       state->stipple_enabled>1 || state->color_key_enabled>1)
        return fail(error,error_size,"Invalid original material toggle");
    if(state->shade_mode!=1 && state->shade_mode!=2)
        return fail(error,error_size,"Unsupported original shade mode");
    (void)uniform_vertex_colour; /* Native flat varying uses first vertex. */
    if(state->stipple_enabled)
        return fail(error,error_size,"Original alpha stipple pattern is not reconstructed");
    if(!!state->device_texture_token!=!!has_owned_texture)
        return fail(error,error_size,"Original texture binding is not resolved to owned image");
    gp_render_material resolved={GP_BLEND_OFF,(int)state->z_test,
        (int)state->z_write,(int)state->color_key_enabled};
    if(state->alpha_enabled){
        if(state->src_blend==5 && state->dst_blend==6)resolved.blend=GP_BLEND_ALPHA;
        else if(state->src_blend==2 && state->dst_blend==2)resolved.blend=GP_BLEND_ONE_ONE;
        else if(state->src_blend==5 && state->dst_blend==2)resolved.blend=GP_BLEND_ALPHA_ONE;
        else return fail(error,error_size,"Original blend factors are unsupported");
    }
    /* The source TEX key is independent of the device's colour-key state.
     * ONE/ONE ignores texel alpha; discard zero-alpha source texels before
     * fog and depth writes even when the original key state is disabled. */
    if(has_keyed_texels && resolved.blend==GP_BLEND_ONE_ONE)resolved.cutout=1;
    resolved.flat_shading=state->shade_mode==1;
    resolved.affine_texture=(state->known&GP_MS_PERSPECTIVE)&&!state->perspective;
    *out=resolved;
    if(error && error_size)error[0]=0;
    return 1;
}
