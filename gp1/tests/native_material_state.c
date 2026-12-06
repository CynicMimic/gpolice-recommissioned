#include "../src/render/engine_material_state.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void check_sequence(uint32_t mode) {
    gp_engine_material_state s, before;
    gp_engine_material_setup setup = { mode, 5, 6, 1 };
    assert(gp_engine_material_begin(&s, &setup));
    assert(s.z_test == 0 && s.shade_mode == 2);
    assert(s.src_blend == 5 && s.dst_blend == 6);
    assert(s.stipple_enabled == (mode == 27));
    assert(s.color_key_enabled == 0);
    assert((s.known & (GP_MS_TEXTURE | GP_MS_Z_WRITE)) == 0);
    assert((s.known & GP_MS_ALPHA) == (mode == 27 ? GP_MS_ALPHA : 0));
    assert(s.transition_count == 0);

    /* Textured opaque -> translucent -> keyed -> untextured -> inherited. */
    const struct { uint32_t id, value; } events[] = {
        {1, 0x1234}, {7, 1}, {14, 1}, {mode, 1}, {19, 5}, {20, 6},
        {41, 1}, {1, 0}, {41, 0}, {mode, 0}, {19, 2}, {20, 2},
        {1, 0xabcd}, {33, 1}, {33, 0}
    };
    for (size_t i = 0; i < sizeof(events) / sizeof(events[0]); ++i) {
        assert(gp_engine_material_apply(&s, events[i].id, events[i].value));
        assert(s.transition_count == i + 1);
        if (i == 0) assert((gp_engine_material_missing(&s) & GP_MS_Z_WRITE) != 0);
        if (i == 2 && mode == 33)
            assert((gp_engine_material_missing(&s) & GP_MS_ALPHA) != 0);
    }
    assert(s.device_texture_token == 0xabcd && s.src_blend == 2 && s.dst_blend == 2);
    assert(s.color_key_enabled == 0 && s.stipple_enabled == 0);
    assert((gp_engine_material_missing(&s) & GP_MS_ALPHA) ==
           (mode == 33 ? GP_MS_ALPHA : 0));

    before = s;
    assert(!gp_engine_material_apply(&s, 14, 2));
    assert(!gp_engine_material_apply(&s, 999, 0));
    assert(memcmp(&before, &s, sizeof(s)) == 0);
    assert(gp_engine_material_apply(&s, 27, 0));
    assert(gp_engine_material_missing(&s) == 0);
}

static void check_polygon_variants(void) {
    const uint32_t entries[8] = {
        0x00496530, 0x004968AC, 0x00497368,
        0x0049777C, 0x00497BAC, 0x00497FD4,
        0x00496C30, 0x00496FC4
    };
    unsigned cases = 0;
    for (unsigned mode = 0; mode < 2; ++mode)
    for (unsigned entry = 0; entry < 8; ++entry)
    for (unsigned shade = 0; shade < 2; ++shade)
    for (unsigned alpha = 0; alpha < 2; ++alpha)
    for (unsigned texture = 0; texture < 2; ++texture)
    for (unsigned opacity = 0; opacity < 2; ++opacity) {
        gp_engine_material_state s;
        gp_engine_material_setup setup = {mode ? 33u : 27u, 5, 6, 0};
        gp_engine_polygon_cache cache = {
            0xCD00u | (shade ? 2u : 0u) | (alpha ? 8u : 0u),
            texture ? 0x7654u : 0u
        };
        gp_engine_polygon_events out;
        gp_engine_material_event expected[3];
        unsigned n = 0;
        uint32_t expected_word = cache.current_state_word;
        uint32_t expected_texture = cache.current_device_texture_token;
        const int want_shade = entry == 0 || entry == 1 || entry == 6 || entry == 7 ? 0 : 1;
        const int enable = entry == 1 || entry == 3 || entry == 5 || entry == 7;
        assert(gp_engine_material_begin(&s, &setup));
        if (texture) {
            expected[n++] = (gp_engine_material_event){1, 0};
            expected_texture = 0;
        }
        if ((int)shade != want_shade) {
            expected[n++] = (gp_engine_material_event){9, want_shade ? 2u : 1u};
            expected_word ^= 2u;
        }
        if (!enable && alpha) {
            expected[n++] = (gp_engine_material_event){setup.alpha_state_id, 0};
            expected_word &= ~8u;
        } else if (enable && !alpha && opacity) {
            expected[n++] = (gp_engine_material_event){setup.alpha_state_id, 1};
            expected_word |= 8u;
        }
        memset(&out, 0xa5, sizeof(out));
        assert(gp_engine_material_polygon_variant(&s, &cache, entries[entry],
                                                   opacity, &out));
        assert(out.event_count == n);
        for (unsigned i = 0; i < n; ++i) {
            assert(out.events[i].id == expected[i].id);
            assert(out.events[i].value == expected[i].value);
        }
        assert(cache.current_state_word == expected_word);
        assert(cache.current_device_texture_token == expected_texture);
        assert(s.transition_count == n);
        if (n && expected[n - 1].id == setup.alpha_state_id) {
            if (mode) assert(s.stipple_enabled == expected[n - 1].value);
            else assert(s.alpha_enabled == expected[n - 1].value);
        }
        ++cases;
    }
    assert(cases == 256);
    {
        gp_engine_material_state s = {0}, old_s;
        gp_engine_polygon_cache cache = {0x1234, 0x5678}, old_cache;
        gp_engine_polygon_events out = {{{77, 88}}, 1}, old_out;
        s.alpha_state_id = 27;
        old_s = s; old_cache = cache; old_out = out;
        assert(!gp_engine_material_polygon_variant(&s, &cache, 0x0049FA10,
                                                    1, &out));
        assert(memcmp(&s, &old_s, sizeof(s)) == 0);
        assert(memcmp(&cache, &old_cache, sizeof(cache)) == 0);
        assert(memcmp(&out, &old_out, sizeof(out)) == 0);
    }
}

static void check_line_variants(void) {
    const uint32_t entries[6] = {
        0x00495020, 0x00495274, 0x00495568,
        0x004958A0, 0x00495CA8, 0x004960BC
    };
    const uint32_t alphas[4] = {0, 128, 255, 256};
    unsigned cases = 0;
    for (unsigned mode = 0; mode < 2; ++mode)
    for (unsigned entry = 0; entry < 6; ++entry)
    for (unsigned shade = 0; shade < 2; ++shade)
    for (unsigned blend = 0; blend < 2; ++blend)
    for (unsigned texture = 0; texture < 2; ++texture)
    for (unsigned opacity = 0; opacity < 2; ++opacity)
    for (unsigned alpha_index = 0; alpha_index < 4; ++alpha_index) {
        gp_engine_material_state s;
        gp_engine_material_setup setup = {mode ? 33u : 27u, 5, 6, 0};
        gp_engine_polygon_cache cache = {
            0xCDEF00u | (shade ? 2u : 0u) | (blend ? 8u : 0u),
            texture ? 0x3210u : 0u
        };
        gp_engine_polygon_events out;
        gp_engine_material_event expected[3];
        unsigned n = 0;
        uint32_t expected_word = cache.current_state_word;
        uint32_t expected_texture = cache.current_device_texture_token;
        uint32_t line_alpha = alphas[alpha_index];
        const int want_shade = entry == 2 || entry == 5;
        const int want_blend = opacity && line_alpha != 255 &&
                               entry != 0 && entry != 3;
        assert(gp_engine_material_begin(&s, &setup));
        if (texture) {
            expected[n++] = (gp_engine_material_event){1, 0};
            expected_texture = 0;
        }
        if ((int)shade != want_shade) {
            expected[n++] = (gp_engine_material_event){9, want_shade ? 2u : 1u};
            expected_word ^= 2u;
        }
        if ((int)blend != want_blend) {
            expected[n++] = (gp_engine_material_event){setup.alpha_state_id,
                                                        want_blend ? 1u : 0u};
            expected_word ^= 8u;
        }
        assert(gp_engine_material_line_variant(&s, &cache, entries[entry],
                                                opacity, line_alpha, &out));
        assert(out.event_count == n);
        for (unsigned i = 0; i < n; ++i) {
            assert(out.events[i].id == expected[i].id);
            assert(out.events[i].value == expected[i].value);
        }
        assert(cache.current_state_word == expected_word);
        assert(cache.current_device_texture_token == expected_texture);
        assert(s.transition_count == n);
        ++cases;
    }
    assert(cases == 768);
}

static void check_sprite_49e9f0(void) {
    const uint32_t alphas[] = {0, 128, 255, 256};
    unsigned cases = 0;
    for (unsigned mode=0; mode<2; ++mode)
    for (unsigned shade=0; shade<2; ++shade)
    for (unsigned blend=0; blend<2; ++blend)
    for (unsigned key_cached=0; key_cached<2; ++key_cached)
    for (unsigned texture=0; texture<2; ++texture)
    for (unsigned opacity=0; opacity<2; ++opacity)
    for (unsigned alpha_index=0; alpha_index<4; ++alpha_index)
    for (unsigned key_flag=0; key_flag<2; ++key_flag)
    for (unsigned key_option=0; key_option<2; ++key_option) {
        gp_engine_material_state s;
        gp_engine_material_setup setup={mode ? 33u : 27u,5,6,0};
        gp_engine_polygon_cache cache={0xABCD0000u | (shade?2u:0u) |
            (blend?8u:0u) | (key_cached?4u:0u),texture?99u:42u};
        gp_engine_polygon_events out;
        gp_engine_material_event expected[4];
        uint32_t word=cache.current_state_word, token=cache.current_device_texture_token;
        unsigned n=0;
        int want_alpha=opacity && alphas[alpha_index]!=255;
        assert(gp_engine_material_begin(&s,&setup));
        if (texture) {expected[n++]=(gp_engine_material_event){1,42};token=42;}
        if (shade) {expected[n++]=(gp_engine_material_event){9,1};word&=~2u;}
        if (blend && !want_alpha) {expected[n++]=(gp_engine_material_event){setup.alpha_state_id,0};word&=~8u;}
        else if (!blend && want_alpha) {expected[n++]=(gp_engine_material_event){setup.alpha_state_id,1};word|=8u;}
        if (key_flag && !key_option && !key_cached) {expected[n++]=(gp_engine_material_event){41,1};word|=4u;}
        else if (key_flag && key_option && !(word&8u)) {expected[n++]=(gp_engine_material_event){setup.alpha_state_id,1};word|=8u;}
        assert(gp_engine_material_sprite_49e9f0(&s,&cache,42,opacity,
            alphas[alpha_index],key_flag,key_option,&out));
        assert(out.event_count==n);
        for (unsigned i=0;i<n;++i) {
            assert(out.events[i].id==expected[i].id);
            assert(out.events[i].value==expected[i].value);
        }
        assert(cache.current_state_word==word);
        assert(cache.current_device_texture_token==token);
        assert(s.transition_count==n);
        ++cases;
    }
    assert(cases==1024);
}

static void check_rectangle_49fd04(void) {
    const uint32_t alphas[]={0,128,255,256};
    unsigned cases=0;
    for (unsigned mode=0;mode<2;++mode)
    for (unsigned reached=0;reached<2;++reached)
    for (unsigned shade=0;shade<2;++shade)
    for (unsigned blend=0;blend<2;++blend)
    for (unsigned texture=0;texture<2;++texture)
    for (unsigned opacity=0;opacity<2;++opacity)
    for (unsigned ai=0;ai<4;++ai) {
        gp_engine_material_state s;
        gp_engine_material_setup setup={mode?33u:27u,5,6,0};
        gp_engine_polygon_cache cache={0xABCD0000u|(shade?2u:0u)|
            (blend?8u:0u),texture?123u:0u};
        uint32_t word=cache.current_state_word,token=cache.current_device_texture_token;
        gp_engine_polygon_events out;
        gp_engine_material_event expected[3];unsigned n=0;
        assert(gp_engine_material_begin(&s,&setup));
        if (reached) {
            if (texture) {expected[n++]=(gp_engine_material_event){1,0};token=0;}
            if (!shade) {expected[n++]=(gp_engine_material_event){9,2};word|=2u;}
            int want_alpha=opacity && alphas[ai]!=255;
            if (blend && !want_alpha) {expected[n++]=(gp_engine_material_event){setup.alpha_state_id,0};word&=~8u;}
            else if (!blend && want_alpha) {expected[n++]=(gp_engine_material_event){setup.alpha_state_id,1};word|=8u;}
        }
        assert(gp_engine_material_rectangle_49fd04(&s,&cache,reached,opacity,
            alphas[ai],&out));
        assert(cache.current_state_word==word && cache.current_device_texture_token==token);
        assert(out.event_count==n && s.transition_count==n);
        for(unsigned i=0;i<n;++i) {
            assert(out.events[i].id==expected[i].id);
            assert(out.events[i].value==expected[i].value);
        }
        ++cases;
    }
    assert(cases==256);
}

static void check_image_4a6900(void) {
    const uint32_t tokens[6]={10,20,0,40,50,60};
    for(unsigned mode=0;mode<2;++mode)
    for(unsigned draw=0;draw<2;++draw)
    for(unsigned shade=0;shade<2;++shade)
    for(unsigned alpha=0;alpha<2;++alpha)
    for(unsigned texture=0;texture<2;++texture) {
        gp_engine_material_state s;
        gp_engine_material_setup setup={mode?33u:27u,5,6,0};
        gp_engine_polygon_cache cache={0xA5B600F0u|(shade?2u:0u)|
            (alpha?8u:0u),texture?999u:0u};
        gp_engine_image_events out;
        uint32_t word=cache.current_state_word,token=cache.current_device_texture_token;
        assert(gp_engine_material_begin(&s,&setup));
        assert(gp_engine_material_image_4a6900(&s,&cache,draw,0,777,tokens,&out));
        if(draw){word&=~0xAu;token=tokens[5];}
        assert(cache.current_state_word==word && cache.current_device_texture_token==token);
        assert(out.event_count==(draw?19u:0u) && s.transition_count==out.event_count);
        if(draw)assert(out.events[0].id==1 && out.events[0].value==777);
        for(unsigned tile=0;tile<draw*6;++tile) {
            assert(out.events[1+tile*3].id==1 && out.events[1+tile*3].value==tokens[tile]);
            assert(out.events[1+tile*3+1].id==setup.alpha_state_id && out.events[1+tile*3+1].value==0);
            assert(out.events[1+tile*3+2].id==9 && out.events[1+tile*3+2].value==1);
        }
    }
    {
        gp_engine_material_state state,cached,old_state;
        gp_engine_material_setup setup={27,5,6,0};
        gp_engine_polygon_cache cache={0x12345,99},cached_cache=cache,old_cache;
        gp_engine_image_events out,cached_events;
        assert(gp_engine_material_begin(&state,&setup));
        cached=state;old_state=state;old_cache=cache;
        assert(!gp_engine_material_image_4a6900(&state,&cache,
            GP_IMAGE_MATERIAL_POST_CREATE,0,777,tokens,&out));
        assert(!memcmp(&state,&old_state,sizeof state));
        assert(!memcmp(&cache,&old_cache,sizeof cache));
        assert(gp_engine_material_image_4a6900(&state,&cache,
            GP_IMAGE_MATERIAL_POST_CREATE,1,777,tokens,&out));
        assert(gp_engine_material_image_4a6900(&cached,&cached_cache,
            GP_IMAGE_MATERIAL_CACHED,0,777,tokens,&cached_events));
        assert(!memcmp(&state,&cached,sizeof state));
        assert(!memcmp(&cache,&cached_cache,sizeof cache));
        assert(!memcmp(&out,&cached_events,sizeof out));
    }
}

static void check_aux_variants(void) {
    const uint32_t entries[2]={0x0049EFC8,0x004A00CC};
    const uint32_t alphas[4]={0,128,255,256};
    unsigned cases=0;
    for(unsigned family=0;family<2;++family)
    for(unsigned mode=0;mode<2;++mode)
    for(unsigned reach=0;reach<2;++reach)
    for(unsigned shade=0;shade<2;++shade)
    for(unsigned blend=0;blend<2;++blend)
    for(unsigned texture=0;texture<2;++texture)
    for(unsigned opacity=0;opacity<2;++opacity)
    for(unsigned ai=0;ai<4;++ai) {
        gp_engine_material_state s, reference;
        gp_engine_material_setup setup={mode?33u:27u,5,6,0};
        gp_engine_polygon_cache cache={0xCAFE0000u|(shade?2u:0u)|
            (blend?8u:0u),texture?42u:0u}, reference_cache;
        gp_engine_polygon_events out, expected;
        assert(gp_engine_material_begin(&s,&setup));
        reference=s;reference_cache=cache;
        if(family==0 && !reach) {
            assert(!gp_engine_material_aux_variant(&s,&cache,entries[family],
                reach,opacity,alphas[ai],&out));
            assert(!memcmp(&s,&reference,sizeof s));
            assert(!memcmp(&cache,&reference_cache,sizeof cache));
            continue;
        }
        assert(gp_engine_material_rectangle_49fd04(&reference,&reference_cache,
            reach,opacity,alphas[ai],&expected));
        assert(gp_engine_material_aux_variant(&s,&cache,entries[family],
            reach,opacity,alphas[ai],&out));
        assert(!memcmp(&s,&reference,sizeof s));
        assert(!memcmp(&cache,&reference_cache,sizeof cache));
        assert(!memcmp(&out,&expected,sizeof out));
        ++cases;
    }
    assert(cases==384);
}

int main(void) {
    gp_engine_material_state s;
    gp_engine_material_setup invalid = {14, 5, 6, 0};
    memset(&s, 0xa5, sizeof(s));
    gp_engine_material_state before = s;
    assert(!gp_engine_material_begin(&s, &invalid));
    assert(memcmp(&s, &before, sizeof(s)) == 0);
    assert(gp_engine_material_missing(NULL) != 0);
    check_sequence(27);
    check_sequence(33);
    check_polygon_variants();
    check_line_variants();
    check_sprite_49e9f0();
    check_rectangle_49fd04();
    check_image_4a6900();
    check_aux_variants();
    puts("material-state ordered sequences: PASS");
    return 0;
}
