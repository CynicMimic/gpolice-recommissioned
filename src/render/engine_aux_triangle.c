#include "engine_aux_triangle.h"
#include "engine_live_material.h"
#include "native_session.h"

#include <stdio.h>
#include <stdlib.h>

static void reject(const char *why) {
    fprintf(stderr,"[native-aux-triangle] %s; refusing legacy graphics fallback\n",why);
    abort();
}
static int32_t signed_word(uint32_t value) {
    return (int32_t)(value <= INT32_MAX ? (int64_t)value :
                     (int64_t)value - INT64_C(4294967296));
}
static void packed_colour(gp_render_vertex *vertex,uint32_t r,uint32_t g,uint32_t b) {
    /* The original uses shifts and OR without masking oversized channels. */
    uint32_t packed = UINT32_C(0xff000000) | (r << 16) | (g << 8) | b;
    vertex->rgba[0] = (uint8_t)(packed >> 16);
    vertex->rgba[1] = (uint8_t)(packed >> 8);
    vertex->rgba[2] = (uint8_t)packed;
    vertex->rgba[3] = (uint8_t)(packed >> 24);
}
int gp_engine_decode_aux_triangle_49fa10(
    const gp_engine_aux_triangle_input *input,gp_engine_aux_triangle *out) {
    gp_engine_aux_triangle next = {0};
    uint32_t xy[3][2];
    if (!input || !out) return 0;
    xy[0][0]=input->x0;xy[0][1]=input->y0;
    xy[1][0]=input->x1;xy[1][1]=input->y1;
    xy[2][0]=input->stack_words[0];xy[2][1]=input->stack_words[1];
    for (unsigned i=0;i<3;i++) {
        gp_render_vertex *v=&next.vertices[i];
        v->x=(float)signed_word(xy[i][0]);
        v->y=(float)signed_word(xy[i][1]);
        v->depth=1.f;v->reciprocal_w=1.f;
        v->u=i==2?0.1f:0.f;
        v->v=i?0.1f:0.f;
        packed_colour(v,input->stack_words[2+i*3],
                         input->stack_words[3+i*3],
                         input->stack_words[4+i*3]);
        next.indices[i]=i;
    }
    next.opacity_argument=input->stack_words[11];
    *out=next;
    return 1;
}
static uint32_t read_word(const gp_engine_view *view,uint32_t address) {
    uint8_t bytes[4];
    if (address>UINT32_MAX-3 || !view->read(view->context,address,bytes,4))
        reject("Unmapped original triangle argument/state");
    return (uint32_t)bytes[0]|((uint32_t)bytes[1]<<8)|
           ((uint32_t)bytes[2]<<16)|((uint32_t)bytes[3]<<24);
}
int gp_native_aux_triangle_entry(uint32_t x0,uint32_t y0,uint32_t x1,
                                 uint32_t y1,uint32_t stack) {
    gp_engine_view view;
    gp_engine_aux_triangle_input input={.x0=x0,.y0=y0,.x1=x1,.y1=y1};
    gp_engine_aux_triangle decoded;
    gp_engine_material_owner *owner;
    gp_engine_polygon_events events;
    uint32_t texture=0;
    if (!gp_native_engine_view(&view)) return 0;
    if (stack>UINT32_MAX-48) reject("Invalid original triangle stack");
    for (unsigned i=0;i<12;i++)
        input.stack_words[i]=read_word(&view,stack+4+4*i);
    if (!gp_engine_decode_aux_triangle_49fa10(&input,&decoded))
        reject("Invalid original triangle arguments");
    owner=gp_native_material_owner();
    if (!owner) reject("Inherited triangle material owner absent");
    if (!gp_engine_material_aux_triangle_49fa10(&owner->state,&owner->current,
            read_word(&view,0x579604),decoded.opacity_argument,&events))
        reject("Inherited triangle material transition rejected");
    gp_native_material_commit();
    int keyed_texture=0;
    if (owner->state.device_texture_token) {
        gp_engine_texture image;
        if (!gp_native_session_texture_for_token(owner->state.device_texture_token,
                                                 &image))
            reject("Inherited triangle texture token has no owned resource");
        texture=image.texture;
        keyed_texture=!!(image.flags&1);
    }
    if (!gp_native_material_draw(texture,keyed_texture,decoded.vertices,3,decoded.indices,3,1.f,NULL))
        reject(gp_render_error());
    return 1;
}
