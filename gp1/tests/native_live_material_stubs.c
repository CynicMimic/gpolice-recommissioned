#include "engine_live_material.h"

#include <stdlib.h>

/* Standalone geometry fixtures intentionally have no session owner. Their
 * legacy-class assertions exercise only the unbound adapter branch. */
gp_engine_material_owner *gp_native_material_owner(void) { return NULL; }
void gp_native_material_commit(void) { abort(); }
int gp_native_material_draw(uint32_t texture,int keyed_texture,const gp_render_vertex *vertices,
    size_t count,const uint32_t *indices,size_t index_count,float visibility,
    const uint8_t fog[3]) {
    (void)texture; (void)keyed_texture; (void)vertices; (void)count; (void)indices;
    (void)index_count; (void)visibility; (void)fog;
    abort();
}
int gp_native_material_draw_projected(uint32_t texture,int keyed_texture,const gp_render_vertex *vertices,
    size_t count,const uint32_t *indices,size_t index_count,float visibility,
    const uint8_t fog[3]) {
    return gp_native_material_draw(texture,keyed_texture,vertices,count,indices,index_count,visibility,fog);
}
int gp_native_material_lines(const gp_render_vertex *vertices,size_t count) {
    (void)vertices; (void)count;
    abort();
}

void gp_native_material_depth_layer(unsigned layer){(void)layer;}

int gp_native_material_draw_plain(unsigned palette_index,const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t ni){
 (void)palette_index;return gp_native_material_draw_projected(0,0,v,n,idx,ni,1,NULL);
}
/* Resident runs (12 December 2026): no fixture with these stubs has a bound
 * owner, so the bridge never reaches its run path here. */
int gp_native_material_effect_trace(void){return 0;}
gp_render_material gp_native_material_projected(uint32_t texture,int keyed_texture){
    (void)texture;(void)keyed_texture;abort();
}
int gp_native_material_draw_projected_fans(const gp_render_material *material,uint32_t texture,int keyed_texture,
    const gp_render_fan *fans,size_t count,float visibility,const uint8_t fog[3]){
    (void)material;(void)texture;(void)keyed_texture;(void)fans;(void)count;(void)visibility;(void)fog;abort();
}
