#include "render/engine_texture.h"
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "host.h"
#include "win32hle.h"
#include "movie_kernel.h"
#include "controls.h"
#include "input_host.h"
#include "bindings.h"
#include "control_menu.h"
#include "crash.h"
#include "config.h"
#include "camera_tools.h"
#include "keyboard_config.h"
#include "mouse_menu.h"
#include "graphics_menu.h"
#include "graphics_settings.h"
#include "render/native_haze.h"
#include "debug_tools.h"
#include "demo_tools.h"
#include "demo_bar.h"
#include "world_options.h"
#include "ship_collisions.h"
#include "projection.h"
#include "diagnostics.h"
#include "render/native_session.h"
#include "render/hud_text.h"
#include "render/map_text.h"
#include "render/frontend_background.h"
#include "render/movie_frame.h"
#include "render/fps_overlay.h"
#include "render/shadows/native_shadow_live.h"
#include "resource_overrides.h"
#include <SDL2/SDL.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

uint32_t gp_load_snapshot(const char *path);
void gp_register_compat(void);
void gp_register_music(void);
void gp_register_input(void);
void gp_music_poll(void);
static GPConfig config;
static char menu_pack[PATH_MAX],monitor_pack[PATH_MAX],font_pack[PATH_MAX],hud_pack[PATH_MAX];
static int native_graphics_overlay(const gp_render_info *info,gp_render_phase phase) {
    if(gp_frontend_loading_active()){gp_frontend_loading_frame();return 1;}
    /* Observe the actual previous presentation before drawing this frame. */
    gp_fps_overlay_presented(info,phase==GP_RENDER_GAME&&!gp_native_movie_active()&&!MEM32(0x532494));
    if(phase==GP_RENDER_FRONTEND){
        gp_render_crt_content(gp_frontend_main_menu_active()&&!gp_debug_tools_page()?GP_CRT_MENU:GP_CRT_DETAIL);
        gp_render_screen_label(NULL);
    }
    return gp_fps_overlay_draw(info,phase==GP_RENDER_GAME,!gp_camera_tools_hide_hud()&&!MEM32(0x532494),0) &&
        gp_debug_tools_draw(info->logical_width,info->logical_height,phase==GP_RENDER_GAME) &&
        gp_demo_bar_draw(info->logical_width,info->logical_height) &&
        gp_graphics_menu_draw(info->logical_width,info->logical_height) &&
        gp_control_menu_draw(info->logical_width,info->logical_height);
}
static int native_graphics_prepare(void) {
    if(gp_render_prepare_window())return 0;
    fprintf(stderr,"[native-render] %s\n",gp_render_error());return -1;
}
static int native_graphics_open(void *window) {
    if(gp_render_open(window))return 0;
    fprintf(stderr,"[native-render] %s\n",gp_render_error());return -1;
}
static void native_graphics_present(void) {
    gp_render_present();gp_render_info info;
    if(gp_render_get_info(&info)) {
        gp_fps_overlay_presented(&info,info.last_present_phase==GP_RENDER_GAME&&!gp_native_movie_active()&&!gp_frontend_loading_active()&&!MEM32(0x532494));
        if(info.logical_width>0&&info.logical_height>0)
            hle_screen_native_view(info.logical_width,info.logical_height,info.x,info.y,info.width,info.height);
    }
}
static void native_graphics_close(void) {
    gp_control_menu_close();gp_graphics_menu_close();gp_native_engine_after_frame(NULL);gp_native_engine_overlay(NULL);gp_fps_overlay_reset();
    gp_native_movie_detach();gp_frontend_images_detach();gp_native_shadow_live_detach();gp_native_session_detach();gp_render_close();
}
static void mouse_settings_applied(const GPConfig *accepted,void *context) {
    (void)context; config=*accepted; gp_controls_configure(&config);gp_graphics_menu_accept_external(&config);
    gp_input_controller_configure(&config);
    gp_render_bloom_shortcut(gp_sdl_scancode(gp_config_int(&config,"DebugKey","Bloom")),gp_input_bloom_down);
    gp_keyboard_configure(&config);gp_keyboard_config_loaded();
}
static int graphics_settings_apply(const GPConfig *next,char *error,size_t size) {
    static int resources_dirty;
    const char *filter=gp_config_string(next,"Graphics","TextureFilterMode"),*aa=gp_config_string(next,"Graphics","ModernAA");
    gp_render_options options={.msaa=!strcmp(aa,"msaa")?gp_config_int(next,"Graphics","MSAASamples"):0,
      .vsync=gp_config_int(next,"Graphics","VSync"),.filter=!strcmp(filter,"crisp-anisotropic")?GP_RENDER_CRISP:!strcmp(filter,"bilinear")?GP_RENDER_BILINEAR:!strcmp(filter,"bilinear-sharp")?GP_RENDER_SHARP_BILINEAR:GP_RENDER_NEAREST,
      .anisotropy=gp_config_int(next,"Graphics","Anisotropy"),.mipmaps=gp_config_int(next,"Graphics","MipmappedFiltering"),.smaa=!strcmp(aa,"smaa"),.aspect=GP_RENDER_ASPECT_AUTO,
      .shadow_softness=gp_config_int(next,"Shadows","SoftnessPixels"),.bloom_strength=gp_config_int(next,"Bloom","Strength")};
    if(!gp_render_update(&options)){if(size)snprintf(error,size,"%s",gp_render_error());return 0;}
    int style=resources_dirty||strcmp(gp_config_string(next,"Frontend","Style"),gp_config_string(&config,"Frontend","Style"));
    int hud=resources_dirty||strcmp(gp_config_string(next,"HUD","Style"),gp_config_string(&config,"HUD","Style"));
    resources_dirty=style||hud;
    if(style){
      if(!gp_frontend_images_select(gp_config_int(next,"Frontend","Enabled"),menu_pack,error,size))return 0;
      if(gp_config_int(next,"Frontend","Enabled")){if(!gp_menu_fonts_configure(font_pack))return 0;}else gp_menu_fonts_configure(NULL);
      if(!gp_render_crt_select(gp_config_int(next,"CRT","Enabled"))){if(size)snprintf(error,size,"%s",gp_render_error());return 0;}
    }
    if(hud){if(gp_config_int(next,"HUD","Remastered")){if(!gp_hud_art_configure(hud_pack))return 0;}else gp_hud_art_configure(NULL);gp_render_hud_configure(gp_hud_art_enabled());}
    if((style||hud)&&!gp_native_session_refresh(error,size))return 0;
    gp_render_bloom_set_enabled(gp_config_int(next,"Bloom","Enabled"));
    const char *haze=gp_config_string(next,"Graphics","Haze");gp_native_haze_configure(!strcmp(haze,"original")?1:!strcmp(haze,"atmospheric")?2:0);gp_render_haze_original(!strcmp(haze,"original"));
    gp_projection_configure_degrees(gp_config_int(next,"Camera","FOVDegrees"));
    const char *mode=gp_config_string(next,"Camera","DrawDistanceMode");
    GPWorldOptions world={!strcmp(mode,"atmosphere")?GP_WORLD_ATMOSPHERE:!strcmp(mode,"unlimited")?GP_WORLD_UNLIMITED:GP_WORLD_ORIGINAL,
      100,gp_config_int(next,"Camera","DrawDistanceUnits"),gp_config_int(next,"Camera","DrawDistanceScalePercent"),gp_config_int(next,"Camera","ExtendCivilianRange"),gp_config_int(next,"Graphics","FullDetail")};
    if(!gp_world_options_configure(&world)||!gp_native_shadow_live_configure(gp_config_int(next,"Shadows","Setting"),gp_config_int(next,"Shadows","DrawDistancePercent"),
       gp_config_int(next,"Shadows","Setting")==1?255:(gp_config_int(next,"Shadows","OpacityPercent")*255+50)/100))return 0;
    if(!gp_native_session_resize(gp_config_int(next,"Display","Width"),gp_config_int(next,"Display","Height")))return 0;
    gp_hud_text_configure(gp_config_int(next,"HUD","Remastered")&&!gp_hud_art_enabled()&&gp_config_int(next,"HUD","VectorText"),gp_config_int(next,"HUD","TextStrokePercent"));
    gp_map_text_configure(gp_config_int(next,"HUD","Remastered")&&gp_config_int(next,"HUD","ScaleMap"));
    gp_fps_overlay_configure(gp_config_int(next,"Overlay","ShowFPS"),100,1);
    config=*next;resources_dirty=0;if(size)*error=0;return 1;
}
static void add_controller_mappings(const char *file,int optional) {
    if(!file || !*file || (optional && access(file,F_OK)!=0 && errno==ENOENT))return;
    int count=SDL_GameControllerAddMappingsFromFile(file);
    if(count<0)fprintf(stderr,"[controller] Cannot read mappings from %s: %s\n",file,SDL_GetError());
    else fprintf(stderr,"[controller] Applied mappings from %s (%d new GUIDs)\n",file,count);
}
static void load_controller_mappings(const char *ini_path) {
    /* The SDL mapping API replaces matching GUIDs at the same priority.
     * Apply broad project defaults first, then the player's files. Entries
     * in SDL_GAMECONTROLLERCONFIG retain SDL's higher hint priority. */
    char path[PATH_MAX];
    char *base=SDL_GetBasePath();
    if(base) {
        int n=snprintf(path,sizeof path,"%s../assets/controllers/gamecontrollerdb.txt",base);
        if(n>=0 && (size_t)n<sizeof path)add_controller_mappings(path,0);
        SDL_free(base);
    }
    const char *slash=strrchr(ini_path,'/');
    if(slash) {
        int n=snprintf(path,sizeof path,"%.*s/gamecontrollerdb.txt",(int)(slash-ini_path),ini_path);
        if(n>=0 && (size_t)n<sizeof path)add_controller_mappings(path,1);
    }
    add_controller_mappings(SDL_GetHint(SDL_HINT_GAMECONTROLLERCONFIG_FILE),0);
}

static void gp_pump(void) {
    gp_music_poll();
    hle_screen_pump();
    if(gp_input_controller_movie_skip(gp_native_movie_active())) {
        /* Movies own a nested Win32 message loop and do not poll DirectInput.
         * Use the same Escape messages as the physical keyboard without
         * changing the state of any concurrently held keyboard key. */
        uint32_t window=hle_focus_window();
        if(window) {
            hle_post_message(window,0x100,0x1b,0x00010001);
            hle_post_message(window,0x101,0x1b,0xc0010001);
        }
    }
    gp_diagnostics_poll();
}
static void startup_dialog(uint32_t hwnd,uint32_t id) {
    fprintf(stderr,"[gpolice] Original dialog resource %u created (hwnd %u)\n",id,hwnd);
    if(id==101 && (getenv("GP_AUTOPLAY") || (config.loaded && gp_config_int(&config,"Startup","SkipSelector") && !getenv("GP_SETUP")))) {
        /* Drive the actual Play button (resource control 102), not an edited
         * game variable or a bypassed startup procedure. */
        hle_post_message(hwnd,0x111,102,hle_dialog_item(hwnd,102));
    }
}
int main(int argc, char **argv) {
    if (gp_crash_install() < 0) { perror("crash reporting"); return 1; }
    gp_config_defaults(&config);
    char config_path[PATH_MAX],error[512];
    if(argc==3 && !strcmp(argv[1],"--check-config")) {
        if(gp_config_read(&config,argv[2],error,sizeof error)){fprintf(stderr,"[config] %s\n",error);return 64;}
        gp_config_report(&config,stdout);return 0;
    }
    if (argc != 4 && argc != 5) {
        fprintf(stderr, "usage: %s prepared.gpn game-data private-save-directory [GPoliceNative.ini]\n", argv[0]);
        return 64;
    }
    const char *requested_config=argc==5?argv[4]:getenv("GP_NATIVE_CONFIG");
    const char *diagnostic=getenv("GP_NATIVE_RENDER_DIAGNOSTIC");
    if(diagnostic&&strcmp(diagnostic,"1")) {
        fprintf(stderr,"[native-render] GP_NATIVE_RENDER_DIAGNOSTIC accepts only 1\n");return 64;
    }
    if(!requested_config) {
        char *program=realpath(argv[0],NULL);
        if(!program){perror("executable path");return 1;}
        char *slash=strrchr(program,'/');if(slash)*slash=0;
        int n=snprintf(config_path,sizeof config_path,"%s/GPoliceNative.ini",program);free(program);
        if(n<0||n>=(int)sizeof config_path)return 64;
        requested_config=config_path;
    }
    if(access(requested_config,F_OK)==0 || argc==5 || getenv("GP_NATIVE_CONFIG")) {
        if(gp_config_read(&config,requested_config,error,sizeof error)){fprintf(stderr,"[config] %s\n",error);return 64;}
        fprintf(stderr,"[config] Loaded %s\n",requested_config);
        gp_config_report(&config,stderr);
    } else if(errno!=ENOENT) {perror("configuration");return 1;}
    else if(!gp_graphics_first_run(requested_config,&config,error,sizeof error)){fprintf(stderr,"[config] %s\n",error);return 64;}
    int native_renderer=diagnostic!=NULL ||
        (config.loaded&&!strcmp(gp_config_string(&config,"Native","Renderer"),"opengl"));
    if(native_renderer&&gp_config_validate_opengl(&config,error,sizeof error)){
        fprintf(stderr,"[config] %s\n",error);return 64;
    }
    char ui_font[PATH_MAX],ui_heading[PATH_MAX];
    if(native_renderer) {
        char *program=realpath(argv[0],NULL);
        if(!program){perror("native executable path");return 1;}
        char *slash=strrchr(program,'/');if(slash)*slash=0;
        int m=snprintf(monitor_pack,sizeof monitor_pack,"%s/../assets/monitor/GPoliceMonitor.bin",program);
        int font_n=snprintf(font_pack,sizeof font_pack,"%s/../assets/fonts/GPoliceMenuFonts.bin",program);
        if(font_n>0&&font_n<(int)sizeof font_pack&&strcmp(gp_config_string(&config,"Frontend","Style"),"original"))gp_menu_fonts_configure(font_pack);
        snprintf(ui_font,sizeof ui_font,"%s/../assets/fonts/ui/GraphicsInterface.bin",program);
        snprintf(ui_heading,sizeof ui_heading,"%s/../assets/fonts/ui/GPoliceMenuReconstruction-Regular.ttf",program);
        int hud_n=snprintf(hud_pack,sizeof hud_pack,"%s/../assets/hud/GPoliceHUD.bin",program);
        unsigned hud_intensity=(unsigned)gp_config_int(&config,"HUD","PhosphorIntensity");
        gp_hud_art_set_intensity(hud_intensity);gp_render_hud_intensity(hud_intensity);
        if(gp_config_int(&config,"HUD","Remastered")&&hud_n>0&&hud_n<(int)sizeof hud_pack)gp_hud_art_configure(hud_pack);
        else fprintf(stderr,"[hud-phosphor] Disabled by [HUD] Remastered; previous HUD retained\n");
        gp_render_hud_configure(gp_hud_art_enabled());
        int n=snprintf(menu_pack,sizeof menu_pack,"%s/../assets/menus/GPoliceMenus.bin",program);free(program);
        if(m<0||m>=(int)sizeof monitor_pack)return 64;
        if(n<0||n>=(int)sizeof menu_pack){fprintf(stderr,"[native-render] Artwork path is too long\n");return 64;}
    }
    /* Freeze the launch directory before chdir without resolving a final-file
     * symlink: reads may follow one, but the transactional writer rejects it. */
    char native_config_file[PATH_MAX];
    if(config.loaded) {
        char origin[PATH_MAX];int n;
        if(requested_config[0]=='/')n=snprintf(native_config_file,sizeof native_config_file,"%s",requested_config);
        else {
            if(!getcwd(origin,sizeof origin)){perror("configuration directory");return 1;}
            n=snprintf(native_config_file,sizeof native_config_file,"%s/%s",origin,requested_config);
        }
        if(n<0||n>=(int)sizeof native_config_file){fprintf(stderr,"[config] Native INI path is too long\n");return 64;}
    }
    if(config.loaded&&gp_config_int(&config,"Resources","Enabled")) {
        char override_pack[PATH_MAX];
        const char *slash=strrchr(native_config_file,'/');
        size_t directory=(size_t)(slash-native_config_file);
        int n=snprintf(override_pack,sizeof override_pack,"%.*s/GPoliceOverrides.bin",(int)directory,native_config_file);
        if(n<0||n>=(int)sizeof override_pack){fprintf(stderr,"[resources] Optional pack path is too long; using original resources\n");}
        else gp_resource_overrides_configure(1,override_pack);
    }
    char *exe = realpath(argv[1], NULL), *data = realpath(argv[2], NULL);
    char *save = realpath(argv[3], NULL);
    if (!exe || !data || !save) { perror("paths"); return 1; }
    if (!strcmp(data,save)) { fprintf(stderr,"Save directory must differ from original data\n"); return 1; }
    /* Relative resource names resolve in the installation. The HLE overlay
     * redirects writes to save and reads its overrides before original data. */
    gp_diagnostics_configure(config.loaded&&gp_config_int(&config,"Diagnostics","MemoryLog"));
    /* Input initializes SDL events before screen.c initializes video. Apply
     * the host's existing process-termination policy before either can install
     * SDL signal handlers; a real window close remains a distinct game event. */
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS,"1");
    gp_register_compat();
    gp_register_music();
    recomp_host_init();
    hle_manual_lookup=gp_movie_lookup;
    gp_register_input();
    gp_input_controller_configure(&config);
    gp_render_bloom_shortcut(gp_sdl_scancode(gp_config_int(&config,"DebugKey","Bloom")),gp_input_bloom_down);
    if(gp_config_int(&config,"Controller","Enabled") &&
       (SDL_WasInit(SDL_INIT_GAMECONTROLLER)&SDL_INIT_GAMECONTROLLER))
        load_controller_mappings(native_config_file);
    if (chdir(data)) { perror("data directory"); return 1; }
    hle_set_drive('C', data);
    hle_set_drive('D', data);
    hle_set_overlay(data, save);
    hle_set_command_line("C:\\gpolice.exe");
    const char *key = "Software\\Psygnosis\\Studios\\G-Police";
    hle_reg_set_string(0x80000002u,key,"Path","C:\\");
    hle_reg_set_string(0x80000002u,key,"Resource Path","D:\\");
    hle_reg_set_string(0x80000002u,key,"Configuration File","C:\\gpolice.cfg");
    hle_reg_set_string(0x80000002u,key,"Saved Game File","C:\\gpolice.sav");
    hle_reg_set_string(0x80000002u,key,"Control Method","KEYBOARD");
    hle_reg_set_string(0x80000002u,key,"SysChk","0005002400000000");
    win32hle_trace = getenv("GP_TRACE") != NULL;
    hle_dialog_hook=startup_dialog;
    hle_screen_cursor_hook=hle_cursor_shown;
    if(native_renderer)gp_graphics_display_startup(&config);
    if(config.loaded) {
        hle_screen_configure(gp_config_int(&config,"Display","OutputWidth"),gp_config_int(&config,"Display","OutputHeight"),gp_config_int(&config,"Graphics","VSync"));
        const char *scale=gp_config_string(&config,"Display","ScalingFilter");
        hle_screen_scale(!strcmp(scale,"linear")?"smooth":scale);
        hle_screen_bars(0);
    }
    if(native_renderer) {
        const char *filter=gp_config_string(&config,"Graphics","TextureFilterMode");
        const char *aa=gp_config_string(&config,"Graphics","ModernAA");
        const char *aspect=gp_config_string(&config,"Display","AspectRatio");
        gp_render_options options={!strcmp(aa,"msaa")?gp_config_int(&config,"Graphics","MSAASamples"):0,
            gp_config_int(&config,"Graphics","VSync"),
            !strcmp(filter,"crisp-anisotropic")?GP_RENDER_CRISP:!strcmp(filter,"bilinear")?GP_RENDER_BILINEAR:!strcmp(filter,"bilinear-sharp")?GP_RENDER_SHARP_BILINEAR:GP_RENDER_NEAREST,
            gp_config_int(&config,"Graphics","Anisotropy"),gp_config_int(&config,"Graphics","MipmappedFiltering"),
            !strcmp(aa,"smaa"),
            !strcmp(aspect,"4:3")?GP_RENDER_ASPECT_4_3:!strcmp(aspect,"16:10")?GP_RENDER_ASPECT_16_10:
                !strcmp(aspect,"16:9")?GP_RENDER_ASPECT_16_9:GP_RENDER_ASPECT_AUTO,
            gp_config_int(&config,"Shadows","SoftnessPixels"),
            gp_config_int(&config,"Bloom","Strength")};
        if(!gp_render_configure(&options)){fprintf(stderr,"[native-render] %s\n",gp_render_error());return 64;}
        gp_render_bloom_set_enabled(gp_config_int(&config,"Bloom","Enabled"));
        const char *haze=gp_config_string(&config,"Graphics","Haze");
        gp_native_haze_configure(gp_config_int(&config,"Native","ConfigVersion")<2?2:!strcmp(haze,"original")?1:!strcmp(haze,"atmospheric")?2:0);
        gp_render_haze_original(gp_config_int(&config,"Native","ConfigVersion")>=2&&!strcmp(haze,"original"));
        if(!gp_frontend_images_configure(gp_config_int(&config,"Frontend","Enabled"),menu_pack,error,sizeof error)) {
            fprintf(stderr,"[native-frontend] %s\n",error);return 64;
        }
        if(!gp_render_crt_configure(gp_config_int(&config,"CRT","Enabled"),monitor_pack)){
            fprintf(stderr,"[native-crt] %s\n",gp_render_error());return 64;
        }
        hle_screen_native_point_hook=gp_render_crt_map_pointer;
        hle_screen_native_prepare_hook=native_graphics_prepare;
        hle_screen_native_open_hook=native_graphics_open;
        hle_screen_native_present_hook=native_graphics_present;
        hle_screen_native_close_hook=native_graphics_close;
    }
    if(hle_screen_open("G-Police: Recommissioned",config.loaded&&gp_config_int(&config,"Display","Fullscreen"),getenv("GP_HEADLESS")!=NULL)) return 3;
    if(native_renderer)gp_graphics_display_open(&config);
    hle_set_pump_hook(gp_pump);
    uint32_t entry=gp_load_snapshot(exe);
    if (!entry) return 2;
    if(!gp_ship_collisions_configure(gp_config_int(&config,"Gameplay","CivilianShipCollisions"))) {
        fprintf(stderr,"[ship-collisions] Unexpected OEM collision profiles\n");return 2;
    }
    if(native_renderer) {
        gp_oem_memory memory=gp_oem_runtime_memory();
        const gp_native_session_options options={gp_config_int(&config,"Display","GameWidth"),
            gp_config_int(&config,"Display","GameHeight"),1,2147483648.f};
        if(!gp_native_session_attach(&memory,&options)){fprintf(stderr,"[native-render] Cannot attach diagnostic engine session\n");return 3;}
        if(!gp_native_shadow_live_configure(gp_config_int(&config,"Shadows","Setting"),
            (unsigned)gp_config_int(&config,"Shadows","DrawDistancePercent"),
            gp_config_int(&config,"Shadows","Setting")==1?255:(unsigned)(gp_config_int(&config,"Shadows","OpacityPercent")*255+50)/100)){
            fprintf(stderr,"[native-shadow] Invalid native shadow settings\n");return 64;
        }
        if(!gp_frontend_images_attach(&memory)){fprintf(stderr,"[native-frontend] Cannot attach native image resources\n");return 3;}
        if(!gp_native_movie_attach(&memory,gp_config_int(&config,"Movies","ScaleToHeight"))){fprintf(stderr,"[native-movie] Cannot attach native movie output\n");return 3;}
        if(!gp_fps_overlay_configure(gp_config_int(&config,"Overlay","ShowFPS"),100,1))return 64;
        gp_native_engine_overlay(native_graphics_overlay);
        gp_native_engine_after_frame(gp_graphics_menu_present);
    }
    gp_controls_init(save);
    gp_demo_tools_init(save);
    gp_demo_bar_configure(gp_config_int(&config,"Demo","ShowControls"));
    atexit(gp_demo_tools_shutdown);
    gp_debug_tools_level_selection_configure(gp_config_int(&config,"Debug","LevelSelection"));
    if(config.loaded) {
        gp_controls_configure(&config);
        gp_keyboard_configure(&config);
        gp_hud_text_configure((gp_config_int(&config,"Native","ConfigVersion")<2||gp_config_int(&config,"HUD","Remastered"))&&!gp_hud_art_enabled()&&gp_config_int(&config,"HUD","VectorText"),gp_config_int(&config,"HUD","TextStrokePercent"));
        gp_map_text_configure((gp_config_int(&config,"Native","ConfigVersion")<2||gp_config_int(&config,"HUD","Remastered"))&&gp_config_int(&config,"HUD","ScaleMap"));
        if(!gp_projection_configure(gp_config_int(&config,"Camera","HorPlus"),gp_config_int(&config,"Camera","FOVScalePercent")))return 64;
        if(gp_config_int(&config,"Native","ConfigVersion")>=2)gp_projection_configure_degrees(gp_config_int(&config,"Camera","FOVDegrees"));
        if(native_renderer)gp_control_menu_configure(native_config_file,mouse_settings_applied);
        else gp_mouse_menu_configure(native_config_file,&config,mouse_settings_applied,NULL);
        if(native_renderer)gp_graphics_menu_configure(native_config_file,&config,ui_font,ui_heading,graphics_settings_apply);
        const char *draw_mode=gp_config_string(&config,"Camera","DrawDistanceMode");
        GPWorldOptions world={
            !strcmp(draw_mode,"atmosphere")?GP_WORLD_ATMOSPHERE:!strcmp(draw_mode,"unlimited")?GP_WORLD_UNLIMITED:!strcmp(draw_mode,"percent")?GP_WORLD_PERCENT:GP_WORLD_ORIGINAL,
            gp_config_int(&config,"Camera","DrawDistancePercent"),gp_config_int(&config,"Camera","DrawDistanceUnits"),
            gp_config_int(&config,"Camera","DrawDistanceScalePercent"),gp_config_int(&config,"Camera","ExtendCivilianRange"),gp_config_int(&config,"Graphics","FullDetail")};
        if(!gp_world_options_configure(&world)){fprintf(stderr,"[world] Invalid native world settings\n");return 64;}
        gp_camera_tools_configure(gp_config_int(&config,"FreeCamera","Enabled"),
            gp_config_int(&config,"FreeCamera","Speed"),gp_config_int(&config,"FreeCamera","Sensitivity"),
            gp_config_int(&config,"FreeCamera","InvertY"),gp_config_int(&config,"HUD","Visible"),gp_config_int(&config,"Debug","FOVNumpad"));
    }
    fprintf(stderr,"[gpolice] Running AOT compiled PC entry 0x%08x\n",entry);
    return (int)hle_call_guest(entry,0,NULL);
}
