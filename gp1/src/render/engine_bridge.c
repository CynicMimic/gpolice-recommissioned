#include "engine_geometry.h"
#include "engine_texture.h"
#include "engine_tinted_sprite.h"
#include "engine_quad_family.h"
#include "engine_live_material.h"
#include "native_session.h"
#include "engine_textured_variants.h"
#include "engine_textured_material.h"
#include "shadows/native_shadow_live.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint32_t menu_cursor_handle;
void gp_native_engine_menu_cursor(uint32_t handle){menu_cursor_handle=handle;}
static gp_engine_view active_view;static gp_render_phase active_phase;static int active;
static struct {
    int initialized,enabled;
    uint64_t start_ns,frames,calls;
    uint64_t decode_ns,texture_ns,material_ns,draw_ns;
} engine_perf;
static uint64_t engine_perf_now(void){
    struct timespec t;
    return clock_gettime(CLOCK_MONOTONIC,&t)==0?
        (uint64_t)t.tv_sec*1000000000u+(uint64_t)t.tv_nsec:0;
}
static void engine_perf_record(uint64_t a,uint64_t b,uint64_t c,uint64_t d,uint64_t e){
    if(!a||!b||!c||!d||!e)return;
    engine_perf.calls++;
    engine_perf.decode_ns+=b-a;engine_perf.texture_ns+=c-b;
    engine_perf.material_ns+=d-c;engine_perf.draw_ns+=e-d;
}
static void engine_perf_frame_end(void){
    if(!engine_perf.enabled||active_phase!=GP_RENDER_GAME)return;
    engine_perf.frames++;
    uint64_t now=engine_perf_now();
    if(!now)return;
    if(!engine_perf.start_ns){engine_perf.start_ns=now;return;}
    if(now-engine_perf.start_ns<10000000000ull)return;
    double calls=engine_perf.calls?engine_perf.calls:1;
    double frames=engine_perf.frames?engine_perf.frames:1;
    /* OEM can complete multiple engine passes per presented frame. */
    fprintf(stderr,"[engine-perf] passes=%llu calls=%llu calls/pass=%.1f "
        "us/call decode=%.2f texture=%.2f material=%.2f draw=%.2f "
        "ms/pass total=%.2f\n",
        (unsigned long long)engine_perf.frames,(unsigned long long)engine_perf.calls,
        engine_perf.calls/frames,
        engine_perf.decode_ns/calls/1000.0,engine_perf.texture_ns/calls/1000.0,
        engine_perf.material_ns/calls/1000.0,engine_perf.draw_ns/calls/1000.0,
        (engine_perf.decode_ns+engine_perf.texture_ns+engine_perf.material_ns+engine_perf.draw_ns)/frames/1000000.0);
    engine_perf.start_ns=now;engine_perf.frames=engine_perf.calls=0;
    engine_perf.decode_ns=engine_perf.texture_ns=engine_perf.material_ns=engine_perf.draw_ns=0;
}
static gp_engine_overlay frame_overlay;
static void (*after_frame)(void);
void gp_native_engine_after_frame(void (*callback)(void)){after_frame=callback;}
static void (*game_pass_observer)(void);
void gp_native_engine_game_pass_observer(void (*callback)(void)){game_pass_observer=callback;}
void gp_native_engine_overlay(gp_engine_overlay overlay){frame_overlay=overlay;}
static gp_engine_textures *textures;
static uint8_t fog_colour[3];static int fog_bound;
int gp_native_engine_textures(gp_engine_textures *cache){if(active)return 0;textures=cache;return 1;}
void gp_native_engine_fog_colour(const uint8_t rgb[3]){fog_bound=rgb!=NULL;if(rgb)memcpy(fog_colour,rgb,3);}
static void reject(const char *message){fprintf(stderr,"[native-render] %s; refusing legacy graphics fallback\n",message);abort();}
int gp_native_engine_register_texture(uint32_t handle,uint32_t flags){
    if(gp_native_session_register_texture(handle,flags))return 1;
    if(!textures){if(active)reject("Native frame has no resource owner");return 0;}
    /* Original nonzero registration flag forces a material bit; its meaning
     * is not yet reconstructed. Do not misclassify it as opaque. */
    if(flags)reject("Unsupported original texture registration flags");
    char message[256];int changed=0;
    if(!gp_engine_texture_stage(textures,handle,0,&changed,message,sizeof message))reject(message);
    return 1;
}
static int texture_for_draw(gp_engine_textures *cache,uint32_t handle,gp_engine_texture *out){
    char message[256];
    if(gp_engine_texture_find_handle(cache,handle,out))return 1;
    gp_engine_texture staged;
    if(!gp_engine_texture_metadata(cache,handle,&staged))return 0;
    /* Once uploaded, the direct native image owns its GPU content by stable
     * handle/revision. The OEM CPU loader may evict a tagged descriptor when
     * leaving a mission; that cannot revoke an already-owned native image. */
    if(!gp_engine_texture_ensure(cache,handle,message,sizeof message))reject(message);
    return gp_engine_texture_find_handle(cache,handle,out);
}
static void engine_words(uint32_t address,uint32_t *out,size_t count){
    uint8_t b[32];size_t size=count*4;
    if(count>sizeof b/4 || address>UINT32_MAX-size ||
       !active_view.read(active_view.context,address,b,size))reject("Required native material state is unmapped");
    for(size_t i=0;i<count;i++)out[i]=(uint32_t)b[i*4]|(uint32_t)b[i*4+1]<<8|
        (uint32_t)b[i*4+2]<<16|(uint32_t)b[i*4+3]<<24;
}
static uint32_t engine_word(uint32_t address){
    uint32_t value;engine_words(address,&value,1);return value;
}
static void flat_material(uint32_t entry){
    gp_engine_material_owner *owner=gp_native_material_owner();if(!owner)return;
    gp_engine_polygon_events events;
    if(!gp_engine_material_polygon_variant(&owner->state,&owner->current,entry,engine_word(0x579604),&events))reject("Flat polygon material rejected");
    gp_native_material_commit();
}
static void ui_material(uint32_t entry,uint32_t handle,uint32_t resource_flags,uint32_t alpha,uint32_t flags){
    gp_engine_material_owner *owner=gp_native_material_owner();if(!owner)return;
    gp_engine_texture_slot_link link;if(!gp_native_session_texture_link(handle,0,&link)){
        uint32_t descriptor=engine_word(handle);
        fprintf(stderr,"[native-render] missing UI texture slot entry=%08x handle=%08x descriptor=%08x index=%u active_count=%u\n",entry,handle,descriptor,descriptor&&!(descriptor&3u)?engine_word(descriptor+4)&0xffffu:0,engine_word(0x57964c));
        reject("UI texture registration ownership mismatch");
    }
    if(entry==0x49e9f0){
        gp_engine_polygon_events events;
        if(!gp_engine_material_sprite_49e9f0(&owner->state,&owner->current,link.device_token,engine_word(0x579604),alpha,resource_flags,engine_word(0x5796a0),&events))reject("Sprite material rejected");
    }else{
        gp_engine_ui_material_input input={entry,1,owner->current.current_state_word,owner->current.current_device_texture_token,link.device_token,(uint8_t)resource_flags,engine_word(0x579604),alpha,flags,engine_word(0x5796a0),owner->state.alpha_state_id};
        gp_engine_ui_material_result result;char error[256];
        if(!gp_engine_ui_material_events(&input,&result,error,sizeof error)||!gp_engine_material_apply_ui_result(&owner->state,&owner->current,&input,&result))reject("UI material rejected");
    }
    gp_native_material_commit();
}
static int draw_face(gp_render_class kind,uint32_t texture,unsigned texture_flags,const gp_engine_face *face,float visibility){
    if(gp_native_material_owner()&&!texture&&kind!=GP_RENDER_UI)
        return gp_native_material_draw_plain(face->palette_index,face->vertices,face->vertex_count,face->indices,face->index_count);
    if(gp_native_material_owner())return kind==GP_RENDER_UI?
        gp_native_material_draw(texture,!!(texture_flags&1),face->vertices,face->vertex_count,face->indices,face->index_count,visibility,fog_colour):
        gp_native_material_draw_projected(texture,!!(texture_flags&1),face->vertices,face->vertex_count,face->indices,face->index_count,visibility,fog_colour);
    if(visibility==1)return gp_render_draw(kind,texture,face->vertices,face->vertex_count,face->indices,face->index_count);
    return gp_render_draw_fog(kind,texture,face->vertices,face->vertex_count,face->indices,face->index_count,visibility,fog_colour);
}
int gp_native_engine_begin_phase(const gp_engine_view *view,const float clear_rgb[3],gp_render_phase phase){
    if(active || !view || !view->read)return 0;
    if(!gp_render_begin(phase,view->width,view->height,clear_rgb))return 0;
    if(!engine_perf.initialized){
        const char *enabled=getenv("GP_ENGINE_PERF");
        engine_perf.enabled=enabled&&!strcmp(enabled,"1");engine_perf.initialized=1;
    }
    active_view=*view;active_phase=phase;active=1;
    gp_native_material_depth_layer(phase==GP_RENDER_GAME?1:0);
    gp_native_shadow_live_frame_begin(phase==GP_RENDER_GAME);
    return 1;
}
int gp_native_engine_begin(const gp_engine_view *view,const float clear_rgb[3]){return gp_native_engine_begin_phase(view,clear_rgb,GP_RENDER_GAME);}
int gp_native_engine_end(void){
    if(!active)return 0;
    gp_render_part_span span=gp_render_part_open();
    gp_native_shadow_live_frame_end();
    gp_render_part_close(GP_PART_SHADOWS,span);
    span=gp_render_part_open();
    if(frame_overlay){gp_render_info info;if(!gp_render_get_info(&info)||!frame_overlay(&info,active_phase))return 0;}
    active=0;
    gp_native_material_depth_layer(0);
    int ok=gp_render_end();
    gp_render_part_close(GP_PART_OVERLAY,span);
    if(ok){engine_perf_frame_end();if(game_pass_observer&&active_phase==GP_RENDER_GAME)game_pass_observer();if(after_frame)after_frame();}
    return ok;
}
int gp_native_engine_active(void){return active;}
float gp_native_engine_depth_scale(void){
    if(active_phase!=GP_RENDER_GAME||!gp_native_material_owner())return 0;
    /* OEM 496CAA uses this exact saved/restored transform, not the stale
     * last-shape 53E068 global. Source depth * scale/256 is world distance. */
    uint32_t transform=engine_word(0x53e018);uint16_t scale;
    if(!transform||transform>UINT32_MAX-0x4c||
       !active_view.read(active_view.context,transform+0x4a,&scale,2)||!scale)
        reject("Missing projected model depth scale");
    return scale/4096.f; /* Common world/16 domain shared with native shadow. */
}
int gp_native_engine_view(gp_engine_view *out){if(!active||!out)return 0;*out=active_view;return 1;}
int gp_native_engine_phase(gp_render_phase *out){if(!active || !out)return 0;*out=active_phase;return 1;}
/* Queued objects restore53E010 at48DFA9, and source primitives read these
 * projection fields for each draw. Keep only the frame depth domain cached. */
static gp_engine_view current_world_view(void){
    gp_engine_view view=active_view;
    uint32_t dimensions[2],origin[2];
    engine_words(0x588afc,dimensions,2);engine_words(0x5429d0,origin,2);
    view.width=(int32_t)dimensions[0];view.height=(int32_t)dimensions[1];
    view.origin_x=(int32_t)origin[0];view.origin_y=(int32_t)origin[1];
    view.depth_bias=(int32_t)engine_word(0x53e010);
    view.depth_scale=gp_native_engine_depth_scale();return view;
}
int gp_native_engine_flat_face(uint32_t face_address){
    if(!active)return 0;
    gp_engine_view view=current_world_view();gp_engine_face face;char message[256];
    if(!gp_engine_decode_flat_face_for_gpu(&view,face_address,&face,message,sizeof message)){
        fprintf(stderr,"[native-render] OEM flat face 0x%08x rejected: %s\n",face_address,message);abort();
    }
    flat_material(0x496c30);if(!draw_face(GP_RENDER_OPAQUE,0,0,&face,1))abort();
    return 1;
}
static unsigned material_alpha(void){
    if(!engine_word(0x579604))return 255;
    uint32_t alpha=engine_word(0x579608);if(alpha>255)reject("Original material opacity exceeds8-bit range");return alpha;
}
int gp_native_engine_flat_alpha(uint32_t address){
    if(!active)return 0;
    gp_engine_view view=current_world_view();gp_engine_face face;char message[256];if(!gp_engine_decode_flat_face_for_gpu(&view,address,&face,message,sizeof message))reject(message);
    unsigned alpha=material_alpha();for(size_t i=0;i<face.vertex_count;i++)face.vertices[i].rgba[3]=(uint8_t)alpha;
    flat_material(0x496fc4);if(!draw_face(alpha==255?GP_RENDER_OPAQUE:GP_RENDER_BLEND,0,0,&face,1))reject(gp_render_error());
    return 1;
}
static int textured_face_now(uint32_t address,uint32_t descriptor,int fullbright,unsigned alpha){
    if(!active)return 0;
    uint32_t handle,index=0,record=0;gp_engine_texture_slot_link link={0};
    if(gp_native_material_owner()){
        index=engine_word(descriptor+4)&65535u;record=0x5429e0+index*72u;
        handle=engine_word(record);
        if(!gp_native_session_texture_link(handle,index,&link))reject("Linked polygon texture identity mismatch");
    }else{
        if(descriptor<40)reject("Invalid original TEX resource address");
        handle=engine_word(descriptor-16);
    }
    gp_engine_texture texture;if(!texture_for_draw(textures,handle,&texture))reject("Unregistered native TEX resource handle");
    uint8_t tint[4]={255,255,255,(uint8_t)alpha};float visibility=1;
    if(!fullbright){
        const uint32_t channels[]={0x53e01c,0x53e00c,0x53e004};
        for(unsigned i=0;i<3;i++){uint32_t c=engine_word(channels[i]);if(c>255)reject("Original texture tint exceeds RGB8");tint[i]=(uint8_t)c;}
        if(engine_word(0x579618)){
            if(!fog_bound)reject("Original fog is enabled without a native scene fog colour");
            uint32_t fog=(uint32_t)(int32_t)(int16_t)(engine_word(0x53e06e)>>16)>>6;
            visibility=(fog<255?fog:255)/255.f;
        }
    }
    gp_engine_view view=current_world_view();gp_engine_face face;char message[256];
    if(!gp_engine_decode_textured_face_for_gpu(&view,address,tint,&face,message,sizeof message))reject(message);
    gp_render_class kind=alpha<255?GP_RENDER_BLEND:(texture.flags&1)?GP_RENDER_CUTOUT:GP_RENDER_OPAQUE;
    gp_engine_material_owner *owner=gp_native_material_owner();
    if(owner){
        gp_engine_textured_material_input input={fullbright?(alpha==255?0x49a668:0x49a678):(alpha==255?0x498430:0x498440),(uint32_t)face.vertex_count,owner->current.current_state_word,owner->desired_state_word,owner->current.current_device_texture_token,link.device_token,(uint8_t)(engine_word(record+4)>>8),(uint8_t)(engine_word(descriptor+4)>>16),engine_word(0x579604),alpha,engine_word(0x5796a0),owner->state.alpha_state_id,engine_word(0x5429b8),engine_word(0x5429bc),engine_word(0x5429c0),engine_word(0x5429c4)};
        gp_engine_textured_material_result result;
        if(!gp_engine_textured_material_events(&input,&result,message,sizeof message))reject(message);
        for(size_t i=0;i<result.event_count;i++)if(!gp_engine_material_apply(&owner->state,result.events[i].id,result.events[i].value))reject("Invalid linked polygon material state");
        owner->current.current_state_word=result.cache_word;owner->current.current_device_texture_token=result.bound_texture;gp_native_material_commit();
    }
    if(!draw_face(kind,texture.texture,texture.flags,&face,visibility))reject(gp_render_error());
    return 1;
}
static int textured_face(uint32_t address,uint32_t descriptor,int fullbright,unsigned alpha){
    gp_render_part_span span=gp_render_part_open();
    int ok=textured_face_now(address,descriptor,fullbright,alpha);
    gp_render_part_close(GP_PART_BRIDGE,span);
    return ok;
}
int gp_native_engine_textured_face(uint32_t address,uint32_t descriptor,int fullbright){return textured_face(address,descriptor,fullbright,255);}
int gp_native_engine_textured_alpha(uint32_t address,uint32_t descriptor,int fullbright){
    if(!active)return 0;
    /* These wrappers retain the source alpha even when the blend gate is off.
     * A keyed texture can independently enable alpha in the same callback. */
    unsigned alpha=engine_word(0x579608);if(alpha>255)reject("Original texture opacity exceeds8-bit range");
    return textured_face(address,descriptor,fullbright,alpha);
}
/* 49EB22..49EB58 and 49E574..49E5CE shift and OR the full argument
 * words. Extra bits can spill into the next packed channel. The subsequent
 * blend gate compares the original, unshifted alpha word with 0xff. */
static uint32_t sprite_colour(uint32_t stack,unsigned offset,uint8_t rgba[4]){
    uint32_t red=engine_word(stack+offset),green=engine_word(stack+offset+4);
    uint32_t blue=engine_word(stack+offset+8),alpha=engine_word(stack+offset+12);
    uint32_t packed=(alpha<<24)|(red<<16)|(green<<8)|blue;
    rgba[0]=(uint8_t)(packed>>16);rgba[1]=(uint8_t)(packed>>8);
    rgba[2]=(uint8_t)packed;rgba[3]=(uint8_t)(packed>>24);
    return alpha;
}
static int sprite_draw_alpha(uint32_t handle,const gp_engine_sprite *input,uint32_t raw_alpha);
int gp_native_engine_sprite(uint32_t handle,uint32_t sx,uint32_t sy,uint32_t sw,uint32_t stack){
    if(!active)return 0;
    if(stack>UINT32_MAX-40)reject("Invalid original sprite argument stack");
    gp_engine_sprite sprite={(int32_t)sx,(int32_t)sy,(int32_t)sw,(int32_t)engine_word(stack+4),(int32_t)engine_word(stack+8),(int32_t)engine_word(stack+12),(int32_t)engine_word(stack+16),(int32_t)engine_word(stack+20),{0}};
    uint32_t raw_alpha=sprite_colour(stack,24,sprite.rgba);
    return sprite_draw_alpha(handle,&sprite,raw_alpha);
}
int gp_native_engine_sprite_draw(uint32_t handle,const gp_engine_sprite *input){
    if(!active)return 0;
    if(!input)reject("Missing native sprite descriptor");
    return sprite_draw_alpha(handle,input,input->rgba[3]);
}
static int sprite_draw_alpha(uint32_t handle,const gp_engine_sprite *input,uint32_t raw_alpha){
    if(!active)return 0;
    if(!input)reject("Missing native sprite descriptor");
    gp_engine_sprite sprite=*input;
    uint32_t surface=engine_word(0x53e0b8);
    if(!surface || surface>UINT32_MAX-16)reject("Invalid original sprite surface");
    uint32_t viewport=engine_word(surface+12);
    if(!viewport || viewport>UINT32_MAX-32)reject("Invalid original sprite viewport");
    gp_engine_rect rectangle={(int32_t)engine_word(viewport+8),(int32_t)engine_word(viewport+12),(int32_t)engine_word(viewport+24),(int32_t)engine_word(viewport+28)};
    /* OEM 49EA0C..49EA88 clips and rejects an invisible destination before
     * 49EAA4 tests/loads a tagged TEX handle. A resource from the previous
     * mode may no longer be resident, yet an offscreen sprite is still a
     * valid no-draw call. */
    int64_t cx=sprite.x,cy=sprite.y,cw=sprite.width,ch=sprite.height;
    int64_t sw=sprite.source_width,sh=sprite.source_height;
    if(cw<=0||ch<=0||sw<=0||sh<=0)return 1;
    if(cx<0){sw+=(sw*cx)/cw;cw+=cx;cx=0;}
    if(cy<0){sh+=(sh*cy)/ch;ch+=cy;cy=0;}
    if(cw<=0||ch<=0||sw<=0||sh<=0||cx>=rectangle.width||cy>=rectangle.height)return 1;
    if(cx+cw>rectangle.width)sw=(sw*(rectangle.width-cx))/cw;
    if(cy+ch>rectangle.height)sh=(sh*(rectangle.height-cy))/ch;
    if(sw<=0||sh<=0)return 1;
    gp_engine_texture texture;if(!texture_for_draw(textures,handle,&texture)){
        fprintf(stderr,"[native-render] missing sprite TEX handle=%08x registration_count=%u\n",handle,engine_word(0x57964c));
        reject("Unregistered native sprite resource");
    }
    if(!engine_word(0x579604))sprite.rgba[3]=255;
    gp_engine_face face;char message[256];if(!gp_engine_decode_sprite(&sprite,&rectangle,texture.width,texture.height,&face,message,sizeof message))reject(message);
    if(face.index_count){ui_material(0x49e9f0,handle,texture.flags,raw_alpha,0);if(!draw_face(GP_RENDER_UI,texture.texture,texture.flags,&face,1))reject(gp_render_error());}
    return 1;
}
int gp_native_engine_flagged_sprite(uint32_t handle,uint32_t sx,uint32_t sy,uint32_t sw,uint32_t stack){
    if(!active)return 0;
    if(stack>UINT32_MAX-16)reject("Invalid original flagged sprite argument stack");
    gp_engine_sprite sprite={.source_x=(int32_t)sx,.source_y=(int32_t)sy,.source_width=(int32_t)sw,
        .source_height=(int32_t)engine_word(stack+4),.x=(int32_t)engine_word(stack+8),.y=(int32_t)engine_word(stack+12)};
    uint32_t flags=engine_word(stack+16);
    gp_engine_texture texture;if(!texture_for_draw(textures,handle,&texture))reject("Unregistered native flagged sprite resource");
    uint32_t surface=engine_word(0x53e0b8);
    if(!surface || surface>UINT32_MAX-16)reject("Invalid original flagged sprite surface");
    uint32_t viewport=engine_word(surface+12);
    if(!viewport || viewport>UINT32_MAX-32)reject("Invalid original flagged sprite viewport");
    gp_engine_rect rectangle={(int32_t)engine_word(viewport+8),(int32_t)engine_word(viewport+12),(int32_t)engine_word(viewport+24),(int32_t)engine_word(viewport+28)};
    gp_engine_face face;char message[256];
    if(!gp_engine_decode_flagged_texture_sprite(&sprite,&rectangle,texture.width,texture.height,texture.flags,flags,!!engine_word(0x579604),&face,message,sizeof message))reject(message);
    if(face.index_count){ui_material(0x49c778,handle,texture.flags,255,flags);if(!draw_face(GP_RENDER_UI,texture.texture,texture.flags,&face,1))reject(gp_render_error());}
    return 1;
}
int gp_native_tinted_sprite_entry(uint32_t handle,uint32_t sx,uint32_t sy,uint32_t width,uint32_t stack){
    if(!active)return 0;
    if(stack>UINT32_MAX-32)reject("Invalid original tinted sprite argument stack");
    gp_engine_sprite sprite={.source_x=(int32_t)sx,.source_y=(int32_t)sy,.source_width=(int32_t)width,
        .source_height=(int32_t)engine_word(stack+4),.x=(int32_t)engine_word(stack+8),.y=(int32_t)engine_word(stack+12)};
    uint32_t surface=engine_word(0x53e0b8);
    if(!surface||surface>UINT32_MAX-16)reject("Invalid original tinted sprite surface");
    uint32_t viewport=engine_word(surface+12);
    if(!viewport||viewport>UINT32_MAX-32)reject("Invalid original tinted sprite viewport");
    gp_engine_rect rectangle={(int32_t)engine_word(viewport+8),(int32_t)engine_word(viewport+12),
        (int32_t)engine_word(viewport+24),(int32_t)engine_word(viewport+28)};
    /*The OEM rejects empty destination intersections before touching resources
     * or colour arguments. This also permits offscreen unregistered handles. */
    if(rectangle.width>0&&rectangle.height>0&&(sprite.source_width<=0||sprite.source_height<=0||
       sprite.x>=rectangle.width||sprite.y>=rectangle.height||
       (int64_t)sprite.x+sprite.source_width<=0||(int64_t)sprite.y+sprite.source_height<=0))return 1;
    uint32_t raw_alpha=sprite_colour(stack,16,sprite.rgba);
    gp_engine_texture texture;if(!texture_for_draw(textures,handle,&texture))reject("Unregistered native tinted sprite resource");
    gp_engine_tinted_sprite decoded;char message[256];
    int opacity=!!engine_word(0x579604),keyed_alpha=!!engine_word(0x5796a0);
    if(!gp_engine_decode_tinted_sprite(&sprite,&rectangle,texture.width,texture.height,texture.flags,
        opacity,keyed_alpha,&decoded,message,sizeof message))reject(message);
    decoded.blend_enabled=(opacity&&raw_alpha!=255)||((texture.flags&1u)&&keyed_alpha);
    /*UI blending retains canonical keyed texel transparency. Opaque original
     * draws ignore vertex alpha, including when general opacity is disabled. */
    if(!decoded.blend_enabled)for(size_t i=0;i<decoded.face.vertex_count;++i)decoded.face.vertices[i].rgba[3]=255;
    if(decoded.face.index_count){ui_material(0x49e480,handle,texture.flags,raw_alpha,0);if(!draw_face(GP_RENDER_UI,texture.texture,texture.flags,&decoded.face,1))reject(gp_render_error());}
    return 1;
}
int gp_native_direct_quad_entry(uint32_t handle,uint32_t sx,uint32_t sy,uint32_t width,uint32_t stack){
    if(!active)return 0;
    /* The native page draws this same cursor after its panel, using the original menu cursor coordinates. */
    if(active_phase==GP_RENDER_FRONTEND&&menu_cursor_handle&&handle==menu_cursor_handle)return 1;
    if(stack>UINT32_MAX-19)reject("Invalid original direct quad argument stack");
    uint32_t alpha=engine_word(stack+16);
    /* 49C37B shifts the full word into the packed vertex alpha byte;
     * 49C572 compares that same, unshifted word with 0xff. */
    gp_engine_direct_quad quad={(int32_t)sx,(int32_t)sy,(int32_t)width,
        (int32_t)engine_word(stack+4),(int32_t)engine_word(stack+8),
        (int32_t)engine_word(stack+12),(uint8_t)alpha};
    uint32_t surface=engine_word(0x53e0b8);
    if(!surface||surface>UINT32_MAX-15)reject("Invalid original direct quad surface");
    uint32_t viewport=engine_word(surface+12);
    if(!viewport||viewport>UINT32_MAX-15)reject("Invalid original direct quad viewport");
    gp_engine_rect rectangle={(int32_t)engine_word(viewport+8),(int32_t)engine_word(viewport+12),0,0};
    gp_engine_texture texture;
    if(!texture_for_draw(textures,handle,&texture))reject("Unregistered original direct quad image");
    gp_engine_quad_result decoded;char message[256];
    int opacity=!!engine_word(0x579604),keyed_alpha=!!engine_word(0x5796a0);
    if(!gp_engine_decode_direct_quad(&quad,&rectangle,texture.width,texture.height,texture.flags,
        opacity,keyed_alpha,&decoded,message,sizeof message))reject(message);
    decoded.blend_enabled=(opacity&&alpha!=255)||((texture.flags&1u)&&keyed_alpha);
    if(!decoded.blend_enabled)for(unsigned i=0;i<4;++i)decoded.face.vertices[i].rgba[3]=255;
    ui_material(0x49c2d4,handle,texture.flags,alpha,0);if(!draw_face(GP_RENDER_UI,texture.texture,texture.flags,&decoded.face,1))reject(gp_render_error());
    return 1;
}
static int textured_variant(uint32_t entry,uint32_t address);
/* Texture identity memo (Rewrite 1, 9 December 2026). A face's GPU texture
 * and slot link depend only on its owning handle, registration index and
 * device binding, the texture cache and the registration owner. Every change to
 * those bumps gp_engine_resource_generation, so a memo entry made in the same
 * generation is the result the full lookup would return. GP_MATERIAL_ORACLE=1
 * repeats the full lookup for every hit and stops on any difference. */
typedef struct {
    uint64_t generation;const gp_engine_textures *cache;
    uint32_t handle,index,binding;
    gp_engine_texture texture;gp_engine_texture_slot_link link;
} identity_memo;
static identity_memo identity_memos[256];
/* Fixtures that link the bridge without engine_texture.c get a generation that
 * changes on every call, so the memo never hits and every lookup is full. */
__attribute__((weak)) uint64_t gp_engine_resource_generation(void){static uint64_t g;return ++g;}
static int identity_oracle=-1,identity_memo_on=-1;
static void indexed_identity_full(uint32_t entry,uint32_t address,const gp_engine_textured_variant *decoded,
    uint32_t index,gp_engine_texture *texture,gp_engine_texture_slot_link *link){
    if(!texture_for_draw(textures,decoded->resource_handle,texture)){fprintf(stderr,"[native-render] indexed entry=%08x input=%08x index=%u owner=%08x binding=%08x registrations=%u\n",entry,address,index,decoded->resource_handle,decoded->legacy_texture_binding,engine_word(0x57964c));reject("Indexed polygon native texture unavailable");}
    if(!gp_native_session_texture_link(decoded->resource_handle,index,link)||link->device_token!=decoded->legacy_texture_binding)reject("Indexed polygon texture identity mismatch");
}
static void indexed_identity(uint32_t entry,uint32_t address,const gp_engine_textured_variant *decoded,
    gp_engine_texture *texture,gp_engine_texture_slot_link *link){
    const uint32_t index=(decoded->texture_record_address-0x5429e0)/72;
    if(identity_oracle<0){const char *v=getenv("GP_MATERIAL_ORACLE");identity_oracle=v&&!strcmp(v,"1");
        if(identity_oracle)fprintf(stderr,"[material-oracle] comparing memoised texture identities with full lookups\n");}
    /* GP_TEXTURE_MEMO=0 makes every lookup full, so one player can compare. */
    if(identity_memo_on<0){const char *v=getenv("GP_TEXTURE_MEMO");identity_memo_on=!(v&&!strcmp(v,"0"));
        if(!identity_memo_on)fprintf(stderr,"[texture-memo] off: every indexed face takes the full lookup (GP_TEXTURE_MEMO=0)\n");}
    if(!identity_memo_on){indexed_identity_full(entry,address,decoded,index,texture,link);return;}
    identity_memo *m=&identity_memos[(decoded->resource_handle^(decoded->resource_handle>>9)^index*0x9e37u)&255u];
    if(m->generation==gp_engine_resource_generation()&&m->cache==textures&&m->handle==decoded->resource_handle&&
       m->index==index&&m->binding==decoded->legacy_texture_binding){
        *texture=m->texture;*link=m->link;
        if(identity_oracle){
            gp_engine_texture t;gp_engine_texture_slot_link l;
            indexed_identity_full(entry,address,decoded,index,&t,&l);
            if(t.texture!=texture->texture||t.width!=texture->width||t.height!=texture->height||t.flags!=texture->flags||
               t.revision!=texture->revision||l.owner_handle!=link->owner_handle||l.registration_index!=link->registration_index||
               l.slot_index!=link->slot_index||l.device_token!=link->device_token){
                fprintf(stderr,"[material-oracle] MISMATCH handle=%08x index=%u memo gpu=%u full gpu=%u\n",decoded->resource_handle,index,texture->texture,t.texture);abort();
            }
        }
        return;
    }
    indexed_identity_full(entry,address,decoded,index,texture,link);
    /* Read the generation after the lookup: a first upload bumps it. */
    *m=(identity_memo){gp_engine_resource_generation(),textures,decoded->resource_handle,index,
        decoded->legacy_texture_binding,*texture,*link};
}
/* Engine-bridge polygon work (decode, texture and material) is a frame part;
 * renderer submission inside it is counted separately (docs/FRAME-PARTS.md). */
int gp_native_textured_variant_entry(uint32_t entry,uint32_t address){
    gp_render_part_span span=gp_render_part_open();
    int ok=textured_variant(entry,address);
    gp_render_part_close(GP_PART_BRIDGE,span);
    return ok;
}
static int textured_variant(uint32_t entry,uint32_t address){
    if(!active)return 0;
    uint64_t perf_a=engine_perf.enabled&&active_phase==GP_RENDER_GAME?engine_perf_now():0;
    gp_engine_view view=current_world_view();gp_engine_textured_variant decoded;char error[256];
    if(!gp_engine_decode_textured_variant_for_gpu(&view,entry,address,&decoded,error,sizeof error))reject(error);
    uint64_t perf_b=perf_a?engine_perf_now():0;
    if(!decoded.face.index_count){engine_perf_record(perf_a,perf_b,perf_b,perf_b,perf_b);return 1;}
    gp_engine_texture texture;gp_engine_texture_slot_link link;
    indexed_identity(entry,address,&decoded,&texture,&link);
    uint64_t perf_c=perf_a?engine_perf_now():0;
    gp_engine_material_owner *owner=gp_native_material_owner();if(!owner)reject("Indexed polygon material owner absent");
    /* Read adjacent live OEM words together. This is a per-draw snapshot,
     * never a frame cache: queued objects can change material and fog. */
    uint32_t opacity_fog[6],blend[4];
    engine_words(0x579604,opacity_fog,6);engine_words(0x5429b8,blend,4);
    gp_engine_textured_material_input input={entry,(uint32_t)decoded.face.vertex_count,owner->current.current_state_word,owner->desired_state_word,owner->current.current_device_texture_token,link.device_token,
        (uint8_t)(engine_word(decoded.texture_record_address+4)>>8),(uint8_t)(engine_word(address+4)>>16),opacity_fog[0],opacity_fog[1],engine_word(0x5796a0),owner->state.alpha_state_id,blend[0],blend[1],blend[2],blend[3]};
    gp_engine_textured_material_result result;
    if(!gp_engine_textured_material_events(&input,&result,error,sizeof error))reject(error);
    for(size_t i=0;i<result.event_count;i++)if(!gp_engine_material_apply(&owner->state,result.events[i].id,result.events[i].value))reject("Invalid indexed polygon material transition");
    owner->current.current_state_word=result.cache_word;owner->current.current_device_texture_token=result.bound_texture;gp_native_material_commit();
    float visibility=1;
    if(!decoded.fullbright&&opacity_fog[5]){
        if(!fog_bound)reject("Fog colour unavailable");
        uint32_t fog=(uint32_t)(int32_t)(int16_t)(engine_word(0x53e06e)>>16)>>6;
        visibility=(fog<255?fog:255)/255.f;
    }
    uint64_t perf_d=perf_a?engine_perf_now():0;
    if(!gp_native_material_draw_projected(texture.texture,!!(texture.flags&1),decoded.face.vertices,decoded.face.vertex_count,decoded.face.indices,decoded.face.index_count,visibility,fog_colour))reject(gp_render_error());
    if(perf_a)engine_perf_record(perf_a,perf_b,perf_c,perf_d,engine_perf_now());
    return 1;
}
void gp_native_engine_require_primitive(uint32_t entry){
    if(active){fprintf(stderr,"[native-render] Unimplemented direct engine primitive 0x%08x; refusing legacy graphics fallback\n",entry);abort();}
}
