#include "../src/render/engine_material_state.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    const uint32_t entries[3]={0x49C2D4,0x49C778,0x49E480};
    const uint32_t alphas[4]={0,128,255,256};
    unsigned cases=0;
    for(unsigned family=0;family<3;++family)
    for(unsigned mode=0;mode<2;++mode)
    for(unsigned draw=0;draw<2;++draw)
    for(unsigned shade=0;shade<2;++shade)
    for(unsigned alpha_cached=0;alpha_cached<2;++alpha_cached)
    for(unsigned texture=0;texture<2;++texture)
    for(unsigned opacity=0;opacity<2;++opacity)
    for(unsigned key_flag=0;key_flag<2;++key_flag)
    for(unsigned capability=0;capability<2;++capability)
    for(unsigned ai=0;ai<4;++ai) {
        gp_engine_material_state state;
        gp_engine_material_setup setup={mode?33u:27u,5,6,0};
        gp_engine_polygon_cache cache={0xCAFE0000u|(shade?2u:0u)|
            (alpha_cached?8u:0u),texture?99u:0u},old_cache;
        gp_engine_ui_material_input in={0};
        gp_engine_ui_material_result out;
        char error[128];
        in.entry=entries[family];in.emits_quad=family==0?1:(int)draw;
        in.cache_word=cache.current_state_word;
        in.bound_texture=cache.current_device_texture_token;
        in.texture_binding=42;
        in.resource_flags6=(uint8_t)key_flag;
        in.opacity_enabled=opacity;
        in.alpha=family==1?0:alphas[ai];
        if(in.alpha>255)continue;
        in.sprite_flags=ai&1;
        in.alpha_capability=capability;
        in.alpha_state_id=setup.alpha_state_id;
        assert(gp_engine_material_begin(&state,&setup));
        assert(gp_engine_ui_material_events(&in,&out,error,sizeof error));
        old_cache=cache;
        assert(gp_engine_material_apply_ui_result(&state,&cache,&in,&out));
        assert(cache.current_state_word==out.cache_word);
        assert(cache.current_device_texture_token==out.bound_texture);
        assert(state.transition_count==out.event_count);
        if(!in.emits_quad) {
            assert(!out.event_count);
            assert(!memcmp(&cache,&old_cache,sizeof cache));
        }
        if(out.event_count) {
            const gp_engine_ui_state_event *last=&out.events[out.event_count-1];
            if(last->id==1)assert(state.device_texture_token==last->value);
            if(last->id==9)assert(state.shade_mode==last->value);
            if(last->id==41)assert(state.color_key_enabled==last->value);
        }
        ++cases;
    }
    assert(cases==2560);
    {
        gp_engine_material_state state={0},old_state;
        gp_engine_polygon_cache cache={1,2},old_cache=cache;
        gp_engine_ui_material_input in={.entry=0x49C778,.emits_quad=1,
            .cache_word=1,.bound_texture=2,.alpha_state_id=27};
        gp_engine_ui_material_result out={.emits_quad=1};
        state.alpha_state_id=33;old_state=state;
        assert(!gp_engine_material_apply_ui_result(&state,&cache,&in,&out));
        assert(!memcmp(&state,&old_state,sizeof state));
        assert(!memcmp(&cache,&old_cache,sizeof cache));
    }
    printf("material-state UI adapter: %u combinations PASS\n",cases);
    return 0;
}
