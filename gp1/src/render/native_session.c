/* Direct engine lifecycle. These are source-level reconstructions of engine
 * boundaries; no DirectX object, command buffer or rendered world is read. */
#include "native_session.h"
#include "../crash_context.h"
#include "frontend_background.h"
#include "engine_registration_owner.h"
#include "engine_live_material.h"
#include "engine_material_mode.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static struct {int enabled,selected,initialized,game_dimensions,game_image_reset_pending;gp_oem_memory memory;gp_native_session_options options;gp_oem_resources *owner;gp_engine_textures *textures;gp_engine_registration_owner *registrations;gp_engine_material_owner material;uint64_t frames;} s;
static void diagnostic_state(const char *phase);
static void reject(uint32_t entry,const char *message){
    char detail[1024];snprintf(detail,sizeof detail,"fatal engine=%08x reason=%s resource_owner=%s",entry,message,s.owner?gp_oem_resource_error(s.owner):"absent");
    gp_crash_context_failure(detail);diagnostic_state(s.game_dimensions?"game":"frontend");fprintf(stderr,"[native-render] engine0x%08x: %s; no legacy fallback\n",entry,message);abort();}
static uint32_t read32(uint32_t address){uint8_t b[4];if(!s.memory.read(s.memory.context,address,b,4))reject(address,"unmapped engine state");return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
/* Best effort normal-thread reads: reporting must not recursively reject. */
static uint32_t diagnostic_word(uint32_t address){uint8_t b[4]={0};
    if(!s.memory.read||!s.memory.read(s.memory.context,address,b,4))return UINT32_MAX;
    return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
}
static void diagnostic_state(const char *phase){
    if(!s.enabled)return;
    uint32_t a=diagnostic_word(0x504fd8),b=diagnostic_word(0x504fdc),c=diagnostic_word(0x504fe0);
    gp_render_info renderer={0};gp_render_get_info(&renderer);
    char text[1024];snprintf(text,sizeof text,
        "phase=%s mission_index=%u game_dimensions=%d loading=%d menu_gate=%08x frame=%llu registrations=%u pending_reset=%d\n"
        "graphics animation=%u effect_mode=%d scenery=%u haze=%u lensflare=%u traffic=%u view_depth=%u gamma=%u legacy_filter=%u legacy_aa=%u native_size=%dx%d samples=%u",
        phase,diagnostic_word(0x509e88),s.game_dimensions,gp_frontend_loading_active(),diagnostic_word(0x5324ac),(unsigned long long)s.frames,
        s.registrations?gp_engine_registration_owner_last_index(s.registrations):0,s.game_image_reset_pending,
        (c>>8)&255,(int32_t)diagnostic_word(0x509e70),diagnostic_word(0x509e74),b&255,(a>>8)&255,(b>>8)&255,(b>>16)&255,(b>>24)&255,a&255,c&255,s.options.game_width,s.options.game_height,renderer.samples);
    gp_crash_context_state(text);
}
static void write_bytes(uint32_t address,const void *data,size_t size){if(!s.memory.write(s.memory.context,address,data,size))reject(address,"unmapped engine state destination");}
static void write32(uint32_t address,uint32_t value){uint8_t b[4];for(unsigned i=0;i<4;i++)b[i]=(uint8_t)(value>>(i*8));write_bytes(address,b,4);}
static int registration_mirror(void *context,const gp_engine_registration_mirror_event *e){
    (void)context;
    if(e->kind==GP_REGISTRATION_MIRROR_RESET){
        /* OEM 4A1E10 clears the first dword only. Descriptor +4, the map,
         * and the remaining record fields survive a mode transition. */
        for(uint32_t i=1;i<=e->previous_last_index;i++)write32(0x5429e0+72*i,0);
    }else{
        write_bytes(e->registration_address,e->record.bytes,sizeof e->record.bytes);
        write_bytes(0x5694d0+24*e->slot_index,e->slot.bytes,sizeof e->slot.bytes);
        write32(e->map_address,e->registration_address);
        uint32_t handle=(uint32_t)e->record.bytes[0]|(uint32_t)e->record.bytes[1]<<8|(uint32_t)e->record.bytes[2]<<16|(uint32_t)e->record.bytes[3]<<24;
        if(e->registration_index>UINT16_MAX||!gp_oem_resources_mirror_tex_index(s.owner,handle,e->descriptor_address,(uint16_t)e->registration_index))return 0;
    }
    write32(0x57964c,e->last_index);return 1;
}
int gp_native_session_register_texture(uint32_t handle,uint32_t flags){
    if(!s.enabled)return 0;char error[256];
    if(!gp_engine_registration_owner_register(s.registrations,handle,flags,(uint8_t)read32(0x5796dc),error,sizeof error)){
        char detail[1024];snprintf(detail,sizeof detail,"texture-registration-failed texture=%08x flags=%08x reason=%s owner=%s",handle,flags,error,gp_oem_resource_error(s.owner));
        gp_crash_context_event(detail);fprintf(stderr,"[native-resource-failure] %s\n",detail);
        reject(0x4a1cb4,error);
    }
    if(getenv("GP_RESOURCE_TRACE"))fprintf(stderr,"[resource-trace] registered handle=%08x index=%u\n",handle,gp_engine_registration_owner_last_index(s.registrations));
    return 1;
}
int gp_native_session_texture(uint32_t handle,gp_engine_texture *out){
    if(!s.enabled||!out)return 0;
    gp_engine_texture staged;char error[256];
    if(!gp_engine_texture_metadata(s.textures,handle,&staged))return 0;
    if(!gp_engine_texture_ensure(s.textures,handle,error,sizeof error))reject(0x4a202c,error);
    return gp_engine_texture_find_handle(s.textures,handle,out);
}
int gp_native_session_texture_for_token(uint32_t token,gp_engine_texture *out){
    gp_engine_texture_slot_link link;
    return s.enabled&&out&&gp_engine_registration_owner_lookup_token(s.registrations,token,&link)&&gp_native_session_texture(link.owner_handle,out);
}
/* Fixtures that link this file without engine_texture.c have no texture memo
 * to invalidate; the real counter there overrides this (Rewrite 1). */
__attribute__((weak)) void gp_engine_resource_changed(void){}
int gp_native_session_texture_link(uint32_t handle,uint32_t index,gp_engine_texture_slot_link *out){
    if(!s.enabled)return 0;
    if(index)return gp_engine_registration_owner_resolve(s.registrations,index,handle,out);
    return gp_engine_registration_owner_resolve_image(s.registrations,handle,out);
}
static void reset_resources(int evict_images){
    char event[128];snprintf(event,sizeof event,"resource-reset evict_images=%d registrations=%u",evict_images,s.registrations?gp_engine_registration_owner_last_index(s.registrations):0);gp_crash_context_event(event);
    if(gp_native_engine_active())reject(0x4a1e10,"resource reset during an open frame");
    if(getenv("GP_RESOURCE_TRACE"))fprintf(stderr,"[resource-trace] reset count=%u evict_images=%d\n",s.registrations?gp_engine_registration_owner_last_index(s.registrations):0,evict_images);
    if(s.registrations && !gp_engine_registration_owner_reset(s.registrations))reject(0x4a1e10,"registration reset failed");
    if(!evict_images && s.owner && s.textures && s.registrations)return;
    gp_engine_registration_owner_destroy(s.registrations);s.registrations=NULL;
    gp_native_engine_textures(NULL);gp_engine_textures_destroy(s.textures);s.textures=NULL;
    if(!gp_oem_resources_destroy(s.owner))reject(0x4a1e10,"live original resource leases during reset");
    s.owner=gp_oem_resources_create(&s.memory);if(!s.owner)reject(0x4a1e10,"cannot create native resource owner");
    gp_engine_resources resources=gp_oem_resource_callbacks(s.owner);s.textures=gp_engine_textures_create(&resources);
    if(!s.textures || !gp_native_engine_textures(s.textures))reject(0x4a1e10,"cannot bind native texture cache");
    s.registrations=gp_engine_registration_owner_create(s.textures,&resources,registration_mirror,NULL);
    if(!s.registrations)reject(0x4a1e10,"cannot create native registration owner");
}
int gp_native_session_attach(const gp_oem_memory *memory,const gp_native_session_options *options){
    if(s.enabled || !memory || !memory->read || !memory->write || !memory->call || !options || !isfinite(options->near_depth) || !isfinite(options->far_depth) || options->near_depth<=0 || options->far_depth<=options->near_depth || options->game_width<0 || options->game_height<0 || options->game_width>8192 || options->game_height>8192 || (!!options->game_width!=!!options->game_height))return 0;
    gp_render_info info;if(!gp_render_get_info(&info))return 0;
    gp_engine_resource_changed();s.memory=*memory;s.options=*options;s.enabled=1;reset_resources(1);
    fprintf(stderr,"[native-render] direct native engine session attached; depth domain %.6g..%.6g, game viewport %dx%d (0=original request)\n",options->near_depth,options->far_depth,options->game_width,options->game_height);return 1;
}
void gp_native_session_detach(void){
    if(!s.enabled)return;
    gp_engine_resource_changed();
    if(gp_native_engine_active())gp_native_engine_end();
    gp_native_material_bind(NULL,NULL);gp_engine_registration_owner_destroy(s.registrations);
    gp_native_engine_textures(NULL);gp_engine_textures_destroy(s.textures);
    if(!gp_oem_resources_destroy(s.owner))reject(0,"live leases at native session close");
    memset(&s,0,sizeof s);
}
int gp_native_session_enabled(void){return s.enabled;}
int gp_native_session_resources(gp_engine_resources *out){if(!s.enabled || !s.owner || !out)return 0;*out=gp_oem_resource_callbacks(s.owner);return 1;}
void gp_native_session_mode_event(uint32_t source_site,uint32_t original_mode){
    (void)original_mode;
    if(!s.enabled)return;
    /* OEM 457E33 requests the game-selected mode on mission entry; 42848E
     * requests the menu mode on mission exit. Both can carry the same numeric
     * mode index, so the source owner, not the index, selects native size. */
    if(source_site==0x457e33u){s.game_dimensions=1;s.game_image_reset_pending=1;}
    else if(source_site==0x42848eu)s.game_dimensions=0;
    char event[160];snprintf(event,sizeof event,"transition=%s source=%08x original_mode=%u mission_index=%u",source_site==0x42848eu?"return-to-menu":source_site==0x457e33u?"enter-mission":"mode-change",source_site,original_mode,diagnostic_word(0x509e88));
    gp_crash_context_event(event);diagnostic_state("mode-transition");fprintf(stderr,"[game-transition] %s\n",event);
    if(getenv("GP_RESOURCE_TRACE"))fprintf(stderr,"[resource-trace] mode event=%08x game=%d pending=%d\n",source_site,s.game_dimensions,s.game_image_reset_pending);
}
void gp_native_session_require_frame(uint32_t entry){if(s.enabled && !gp_native_engine_active())reject(entry,"primitive outside an active native frame");}
void gp_native_session_dimensions(uint32_t *width,uint32_t *height,uint32_t source_site){
    /* 469DDC passes literal 640x480 for the frontend. The shared mode-change
     * calls 46A1B6/46A349 run in both directions. 457E33/42848E identify
     * which original caller requested the transition before 5324AC changes. */
    if(s.enabled&&s.options.game_width&&
       s.game_dimensions&&(source_site==0x46a1b6u||source_site==0x46a349u)){
        *width=(uint32_t)s.options.game_width;*height=(uint32_t)s.options.game_height;
    }
}
static void modes(void){
    /* Native logical view sizes, not emulated display modes. SDL owns display
     * selection. Keep the original mode-list consumer's ordinary data shape. */
    static const uint32_t dimensions[][2]={{320,200},{320,240},{512,384},{640,480},{800,600},{1024,768},{1280,960},{1600,1200}};
    for(unsigned i=0;i<8;i++){write32(0x588b10+i*8,dimensions[i][0]);write32(0x588b14+i*8,dimensions[i][1]);}
    unsigned n=8;if(s.options.game_width){write32(0x588b10+n*8,s.options.game_width);write32(0x588b14+n*8,s.options.game_height);n++;}write32(0x588b90,n);
}
static gp_engine_scene_globals scene_globals(void){
    return (gp_engine_scene_globals){read32(0x57963c),read32(0x579644),read32(0x579600),read32(0x579604),read32(0x579608),read32(0x57960c),read32(0x579610),read32(0x579618),read32(0x579624),read32(0x579628),read32(0x57962c),read32(0x579634),read32(0x579638)};
}
static void reset_frame_material(void){
    /* OEM 494D84 invokes 4A09D0 for every scene. It emits the 18-state
     * baseline from the current mode globals and resets the logical cache. */
    gp_engine_initial_input input={read32(0x579610),read32(0x579628),read32(0x5429cc),read32(0x5795b8),read32(0x5429c8),read32(0x579600),read32(0x5429b8),read32(0x5429bc),read32(0x5429c0),read32(0x5429c4),read32(0x57960c),read32(0x579618),read32(0x579624),read32(0x579638)};
    gp_engine_initial_result initial;char error[256];
    if(!gp_engine_material_initial(&input,&initial,error,sizeof error))reject(0x4a09d0,error);
    gp_engine_scene_globals globals=scene_globals();
    /* State 1 and state 14 are absent from 4A09D0. The known native device
     * policy remains an unbound image and enabled depth writes. */
    gp_engine_material_native_baseline baseline={0,1};
    if(!gp_engine_material_owner_begin(&s.material,&input,&initial,&globals,GP_ENGINE_MATERIAL_NATIVE_ALPHA27,&baseline))reject(0x4a09d0,"native material frame reset failed");
    gp_native_material_bind(&s.material,&s.memory);gp_native_material_commit();
}
static void initialize_material(void){
    /* Explicit native capability policy: alpha blending, additive blending and
     * modulated RGBA textures are supported by our GL backend. These are not
     * observations of any historical HAL. Native texture tokens start unbound;
     * depth writes default on and scene state initially disables depth tests. */
    gp_engine_material_mode_input capability={0x10,2,2,8,0,1};
    gp_engine_material_mode_result mode;char error[256];
    if(!gp_engine_material_mode_select(&capability,&mode,error,sizeof error))reject(0x494068,error);
    write32(0x5429b8,mode.primary_src);write32(0x5429bc,mode.primary_dst);
    write32(0x5429c0,mode.secondary_src);write32(0x5429c4,mode.secondary_dst);
    write32(0x5429c8,mode.alpha_state_id);write32(0x5429cc,mode.state21);
    write32(0x5795b8,mode.stipple_setting);write32(0x57969c,0);write32(0x5796a0,1);
    reset_frame_material();
}
static void initialize(void){
    if(!s.selected)reject(0x494068,"native callback selection has not run");
    uint32_t width=read32(0x588afc),height=read32(0x588b00);
    if(!width || !height || width>8192 || height>8192)reject(0x494068,"invalid logical viewport");
    /* Preserve the engine's logical material defaults from4942EE..494360. */
    if(read32(0x52575c)==1){uint8_t zero[0x44]={0};write_bytes(0x5795f8,zero,sizeof zero);
        const uint32_t ones[]={0x579604,0x57960c,0x579610,0x579628,0x57962c};for(unsigned i=0;i<5;i++)write32(ones[i],1);
        write32(0x579600,2);write32(0x579608,127);write32(0x579634,512);write32(0x52575c,0);}
    uint32_t surface=read32(0x53e0b4),context=read32(0x53e0b8);
    if(!surface || !context)reject(0x494068,"original logical surface is absent");
    write32(context+4,surface);write32(surface,width);write32(surface+4,height);write32(surface+8,width);write32(surface+12,0x100);
    write32(0x5429d0,width/2);write32(0x5429d4,height/2);write32(0x5429dc,0);write32(0x5429d8,1);initialize_material();s.initialized=1;
    fprintf(stderr,"[native-render] direct engine initialized %ux%u; no DirectDraw/Direct3D objects\n",width,height);
}
static void begin(void){
    if(!s.initialized)reject(0x494d84,"frame before native scene initialization");
    reset_frame_material();
    gp_engine_view view;char error[256];if(!gp_oem_scene_read(&s.memory,s.options.near_depth,s.options.far_depth,&view,error,sizeof error))reject(0x494d84,error);
    uint32_t packed=read32(0x579624);uint8_t fog[3]={(uint8_t)(packed>>16),(uint8_t)(packed>>8),(uint8_t)packed};gp_native_engine_fog_colour(fog);
    /* 5324AC can remain set while the original frontend mode is restored.
     * The mode request's source caller owns the native phase in that gap. */
    const float black[3]={0};gp_render_phase phase=(!gp_frontend_loading_active()&&s.game_dimensions&&(read32(0x5324ac)&1))?GP_RENDER_GAME:GP_RENDER_FRONTEND;
    static int previous_phase=-1,previous_loading=-1;
    int loading=gp_frontend_loading_active();
    if(previous_phase!=(int)phase||previous_loading!=loading){char event[128];snprintf(event,sizeof event,"screen=%s loading=%d mission_index=%u",phase==GP_RENDER_GAME?"game":"frontend",loading,diagnostic_word(0x509e88));gp_crash_context_event(event);previous_phase=phase;previous_loading=loading;}
    if(s.frames%60==0||loading)diagnostic_state(phase==GP_RENDER_GAME?"game":"frontend");
    if(phase==GP_RENDER_GAME)gp_render_crt_content(GP_CRT_GAME);
    else if(gp_frontend_loading_active())gp_render_crt_content(GP_CRT_LOADING);
    /* Ordinary menu framing is selected by the overlay owner after image
     * draws identify the active page; do not restart its transition here. */
    if(!gp_native_engine_begin_phase(&view,black,phase))reject(0x494d84,gp_render_error());
    write32(0x5429dc,1);write32(0x579688,0);s.frames++;
    if(s.frames<=3)fprintf(stderr,"[native-render] frame%llu phase=%s logical=%dx%d\n",(unsigned long long)s.frames,phase==GP_RENDER_GAME?"game":"frontend",view.width,view.height);
}
static void end(void){if(!gp_native_engine_end())reject(0x494dc0,"end without native frame");write32(0x5429dc,0);}
static void clear(uint32_t index){
    int outside=!gp_native_engine_active();if(outside)begin();
    uint8_t rgb[3]={0};if(outside){if(!s.memory.read(s.memory.context,0x5419cc+(index&255)*3,rgb,3))reject(0x494e00,"missing clear palette");for(unsigned i=0;i<3;i++){if(rgb[i]>63)reject(0x494e00,"invalid clear palette");rgb[i]<<=2;}}
    else if(read32(0x579618)){uint32_t packed=read32(0x579624);rgb[0]=(uint8_t)(packed>>16)&252;rgb[1]=(uint8_t)(packed>>8)&252;rgb[2]=(uint8_t)packed&252;}
    /* A game frame starts black, so painting it black again adds nothing. */
    gp_render_phase phase;
    if(outside&&!(rgb[0]|rgb[1]|rgb[2])&&gp_native_engine_phase(&phase)&&phase==GP_RENDER_GAME){end();return;}
    gp_engine_view view;gp_native_engine_view(&view);float w=(float)view.width,h=(float)view.height;
    gp_render_vertex v[4]={{0,0,0,1,0,0,{0}},{w,0,0,1,0,0,{0}},{w,h,0,1,0,0,{0}},{0,h,0,1,0,0,{0}}};
    for(unsigned i=0;i<4;i++){memcpy(v[i].rgba,rgb,3);v[i].rgba[3]=255;}const uint32_t indices[]={0,1,2,0,2,3};
    if(!gp_render_draw(GP_RENDER_UI,0,v,4,indices,6))reject(0x494e00,gp_render_error());
    if(outside)end();
}
static void material(uint32_t address){
    if(address>UINT32_MAX-68)reject(0x494a18,"invalid material state pointer");
    uint32_t mask=read32(address);
    gp_engine_scene_input input={.before=scene_globals(),.device_mode=read32(0x5429dc),
        .primary_src=read32(0x5429b8),.primary_dst=read32(0x5429bc),
        .secondary_src=read32(0x5429c0),.secondary_dst=read32(0x5429c4),
        .descriptor={(uint8_t)mask,(uint8_t)(mask>>8),read32(address+8),read32(address+12),read32(address+16),read32(address+20),read32(address+24),read32(address+32),read32(address+44),read32(address+48),read32(address+52),read32(address+60),read32(address+64)}};
    gp_engine_scene_result result;char error[256];
    if(!gp_engine_material_scene_events(&input,&result,error,sizeof error))reject(0x494a18,error);
    if(!gp_engine_material_owner_apply_scene(&s.material,&input,&result))reject(0x494a18,"material scene ownership mismatch");
    const gp_engine_scene_globals *g=&result.after;
    write32(0x579600,g->mode600);write32(0x579604,g->opacity_switch604);write32(0x579608,g->opacity608);
    write32(0x57960c,g->state60c);write32(0x579610,g->state610);write32(0x579618,g->value618);write32(0x579624,g->value624);
    write32(0x579628,g->state628);write32(0x57962c,g->value62c);write32(0x579634,g->value634);write32(0x579638,g->value638);
    gp_native_material_commit();uint32_t packed=g->value624;uint8_t fog[3]={(uint8_t)(packed>>16),(uint8_t)(packed>>8),(uint8_t)packed};gp_native_engine_fog_colour(fog);
}
int gp_native_session_entry(uint32_t entry,uint32_t eax,uint32_t edx,uint32_t ebx,uint32_t ecx,uint32_t *result){
    (void)ecx;if(!s.enabled)return 0;if(!result)reject(entry,"missing native entry result");*result=eax;
    switch(entry){
    case 0x4afab0: /* Legacy adapter enumeration is empty for a native backend. */
        write32(eax,0);*result=0;break;
    case 0x4afb94: /* SDL already owns the real native window. */
        write32(0x588000,eax);write32(0x588b08,0);*result=0;break;
    case 0x469eb8:
        if(gp_native_engine_active())reject(entry,"backend selection inside frame");
        s.memory.call(s.memory.context,0x493d28,0);s.selected=1;write32(0x5429d8,1);write32(0x5429dc,0);modes();*result=0;break;
    case 0x4afdbc:
        if(!eax || !edx || eax>8192 || edx>8192)reject(entry,"unsupported native logical dimensions");
        write32(0x588afc,eax);write32(0x588b00,edx);write32(0x588b04,ebx);write32(0x588b0c,1);*result=0;break;
    case 0x494068: initialize();break;
    case 0x4949d4: { /* Engine capability shape, independent of a D3D device. */
        uint8_t caps[0x44]={0};write_bytes(eax,caps,sizeof caps);write32(eax,0x217f);write32(eax+4,8);
        /* OEM 424EAC and Graphics Setup require blend bit 4 for both Haze
         * and Lensflare. Offset 24 also gates keyboard navigation to Haze.
         * Preserve native mode 8 and leave filtering/AA capabilities absent. */
        write32(eax+8,4);write32(eax+24,1);
        /* OEM 43DAFC (menu) and 457F78 (mission assets) both read +0x38.
         * 16 MiB enables every authored tier, including V_HIGH/Extreme.
         * This is a compatibility selection budget, not measured host VRAM
         * or an allocation limit; native image owners enforce real bounds. */
        write32(eax+0x38,16u*1024u*1024u);break;}
    case 0x494a18: material(eax);break;
    case 0x494d84: begin();*result=0;break;
    case 0x494dc0: end();*result=0;break;
    case 0x494e00: clear(eax);break;
    case 0x4b02a4: gp_render_present();break;
    case 0x4b03bc: /* Old front-to-back buffer copy is native retained target. */ break;
    case 0x4a1e10: /* Only the game-entry transition may replace native images.
                     * The game flag remains set during teardown, so it cannot
                     * by itself identify the frontend-return reset. */
        reset_resources(s.game_image_reset_pending);s.game_image_reset_pending=0;
        write32(0x57964c,0);break;
    case 0x4a1e50: if(!gp_engine_textures_suspend(s.textures))reject(entry,gp_render_error());break;
    case 0x4a202c: /* OEM batches atlas uploads. Dedicated native images resolve
                     * their staged source identity on first draw, preserving
                     * registration of unused malformed source bitmaps. */ break;
    case 0x4b0868: modes();*result=0;break;
    case 0x493ccc: if(gp_native_engine_active())end();reset_resources(0);write32(0x5429d8,0);s.initialized=0;*result=0;break;
    case 0x4afd68: if(gp_native_engine_active())end();s.initialized=0;break;
    case 0x4b0184: if(gp_native_engine_active())end();s.initialized=0;break;
    default: reject(entry,"unimplemented native lifecycle operation");
    }return 1;
}

int gp_native_session_resize(int width,int height){
    if(!s.enabled||width<640||height<480||width>8192||height>8192||s.game_dimensions)return 0;
    s.options.game_width=width;s.options.game_height=height;return 1;
}

int gp_native_session_refresh(char *error,size_t size){
 if(!s.enabled||s.game_dimensions)return 0;
 if(!gp_engine_textures_refresh(s.textures,error,size))return 0;
 return 1;
}
