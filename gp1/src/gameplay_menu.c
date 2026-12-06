#include "gameplay_menu.h"
#include "config_store.h"
#include "settings_ui.h"
#include "graphics_menu.h"
#include "ship_collisions.h"
#include "win32hle.h"
#include <stdio.h>
#include <string.h>

/* Each OEM row has a title pointer, a child page and nine bytes of action
 * and animation state. Keep the four original entries intact in guest RAM. */
enum { OPTIONS = 0x506b6e, ROW_BYTES = 17, GAMEPLAY_ROW = 2, ROWS = 5 };
static uint32_t rows;
uint32_t gp_gameplay_menu_bounds;
static const char *ini;
static GPConfig accepted;
static int save_failed;

void gp_gameplay_menu_configure(const char *path, const GPConfig *config) {
    uint32_t original = MEM32(OPTIONS + 8);
    if (original != 0x506b2a || MEM16(OPTIONS) != 4)
        hle_fatal("Unexpected OEM Options menu layout");
    uint8_t *data=hle_alloc(ROWS*(ROW_BYTES+16));
    if(!data)hle_fatal("Insufficient game memory for Options");
    memset(data,0,ROWS*(ROW_BYTES+16));
    rows=hle_va(data);
    gp_gameplay_menu_bounds=rows+ROWS*ROW_BYTES;
    /* Two native pages use the Graphics transition. Each owns its own draft. */
    const int source_rows[ROWS] = {0,1,2,2,3};
    for (unsigned i = 0; i < ROWS; ++i) {
        memcpy(data+i*ROW_BYTES,hle_ptr(original+source_rows[i]*ROW_BYTES),ROW_BYTES);
        uint32_t box=gp_gameplay_menu_bounds+i*16;
        MEM32(box)=125;MEM32(box+8)=515;
        MEM32(box+4)=(GP_OPTIONS_Y+i*GP_OPTIONS_PITCH)*480/GP_PAGE_H;
        MEM32(box+12)=MEM32(box+4)+39;
    }
    MEM32(OPTIONS + 8) = rows;
    MEM16(OPTIONS) = ROWS;
    ini = path;
    accepted = *config;
}

int gp_gameplay_menu_activate(unsigned row) {
    if (!rows || MEM32(0x506c18) != OPTIONS || row != GAMEPLAY_ROW) return 0;
    gp_graphics_game_page_next();
    return 0;
}
int gp_gameplay_enabled(void){return gp_config_int(&accepted,"Gameplay","CivilianShipCollisions");}
int gp_gameplay_failed(void){return save_failed;}
void gp_gameplay_toggle(void) {
    const char *key = "CivilianShipCollisions";
    int enabled = !gp_config_int(&accepted, "Gameplay", key);
    GPConfigChange change = {"Gameplay", key, enabled ? "true" : "false"};
    GPConfig merged;
    char error[256];
    if (gp_config_store(ini, &accepted, &change, 1, &merged, error, sizeof error)) {
        fprintf(stderr, "[gameplay-menu] %s\n", error);
        save_failed = 1;
        /* A concurrent edit can be retried using the latest on-disk value. */
        if (!gp_config_read(&merged, ini, error, sizeof error)) {
            accepted = merged;
            gp_ship_collision_set_preference(gp_config_int(&merged, "Gameplay", key));
        }
    } else {
        accepted = merged;
        gp_ship_collision_set_preference(enabled);
        save_failed = 0;
    }
}

void gp_gameplay_menu_draw(int width, int height) {
    if (!rows || MEM32(0x506c18) != OPTIONS || MEM32(0x506c1c)) return;
    const char *names[]={"SOUND SETUP","CONTROLS","GAME SETUP","GRAPHICS SETUP","BACK"};
    gp_settings_panel(width,height);
    for(unsigned i=0;i<ROWS;i++){
        unsigned colour=MEM16(rows+i*ROW_BYTES+8)?GP_INK_HOT:GP_INK;
        gp_settings_title(names[i],GP_OPTIONS_Y+i*GP_OPTIONS_PITCH,colour);
    }
    float x,y;unsigned mouse;
    if(gp_settings_pointer(&x,&y,&mouse))gp_settings_cursor(x,y);
}
