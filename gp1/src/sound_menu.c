#include "sound_menu.h"
#include "settings_ui.h"
#include "audio_remaster.h"
#include "config_store.h"
#include "win32hle.h"
#include <stdio.h>
#include <string.h>

static const char *ini;
static GPConfig opened;
static const char *const keys[] = {"ReducedScannerNoise", "RemasteredSound"};
static int candidate[2], failed, paint;
static uint32_t labels[2], save_error;

static void apply(const GPConfig *config) {
    gp_audio_scanner_reduction(gp_config_int(config, "Audio", keys[0]));
    gp_audio_remaster_select(gp_config_int(config, "Audio", keys[1]));
}

void gp_sound_menu_configure(const char *path, const GPConfig *config) {
    ini = path;
    opened = *config;
    apply(config);
}

static uint32_t guest_string(const char *text) {
    char *copy = hle_alloc(strlen(text) + 1);
    if (!copy) hle_fatal("Insufficient game memory for Sound Setup.");
    return hle_va(strcpy(copy, text));
}

void gp_sound_menu_open(void) {
    char error[256];
    if (!gp_config_read(&opened, ini, error, sizeof error)) apply(&opened);
    for (unsigned i = 0; i < 2; ++i) candidate[i] = gp_config_int(&opened, "Audio", keys[i]);
    failed = 0;
    if (!labels[0]) {
        labels[0] = guest_string("Reduced Scanner Noise");
        labels[1] = guest_string("Remastered Sound");
        save_error = guest_string("Save failed");
    }
}

int gp_sound_menu_accept(void) {
    GPConfigChange changes[2];
    size_t count = 0;
    for (unsigned i = 0; i < 2; ++i) {
        if (gp_config_int(&opened, "Audio", keys[i]) != candidate[i])
            changes[count++] = (GPConfigChange){"Audio", keys[i], candidate[i] ? "true" : "false"};
    }
    if (!count) return 1;
    GPConfig merged;
    char error[256];
    if (gp_config_store(ini, &opened, changes, count, &merged, error, sizeof error)) {
        fprintf(stderr, "[sound-menu] %s\n", error);
        failed = 1;
        return 0;
    }
    opened = merged;
    apply(&merged);
    return 1;
}

void gp_sound_menu_toggle(unsigned row) {
    unsigned index = row - GP_SOUND_SCANNER_ROW;
    if (index >= 2) return;
    candidate[index] = !candidate[index];
    failed = 0;
    if(gp_settings_available() && !gp_sound_menu_accept())candidate[index]=!candidate[index];
}

/* The original panel slides horizontally. Change both ends of its travel
 * together and keep the title and content animations independent. */
void gp_sound_menu_panel(void) {
    MEM16(0x5068d6) -= 30;
    MEM16(0x5068d8) -= 30;
    MEM16(0x5068da) += 4;
    MEM16(0x5068dc) = 360;
    MEM16(0x5068de) = 246;
}

unsigned gp_sound_menu_hit(int arrows) {
    const unsigned miss = 0x80;
    int x = (int32_t)MEM32(0x5052ec) + 16;
    int y = (int32_t)MEM32(0x5052f0) + 16;
    if(gp_settings_available()){
        float px=x*GP_PAGE_W/640.f,py=y*GP_PAGE_H/480.f;
        if(!arrows && py>=218 && py<=245 && px>=38 && px<=142)return 7;
        if(py<76 || py>=204 || px<184 || px>465)return miss;
        int i=(int)(py-76)/16;
        if(!arrows)return i>=6?GP_SOUND_SCANNER_ROW+i-6:(unsigned)i;
        if(px>=335 && px<358)return 2*(i>=6?3:i);
        if(px>=432 && px<459)return 2*(i>=6?3:i)+1;
        return miss;
    }
    if (!arrows && y >= GP_SOUND_FOOTER_Y && y < GP_SOUND_FOOTER_Y + 16) {
        if (x >= GP_SOUND_LABEL_X && x <= GP_SOUND_LABEL_X + 70) return 6;
        if (x >= GP_SOUND_OK_X && x <= GP_SOUND_OK_X + 30) return 7;
    }
    if (y < 196 || y >= 196 + 8 * 22 || (y - 196) % 22 >= 16) return miss;
    unsigned row = (unsigned)(y - 196) / 22;
    if (!arrows)
        return x >= GP_SOUND_LABEL_X && x <= 435 + GP_SOUND_VALUE_SHIFT ?
            (row >= 6 ? GP_SOUND_SCANNER_ROW + row - 6 : row) : miss;
    x -= GP_SOUND_VALUE_SHIFT;
    /* The extra row reuses the two-way reverb input handler (row 3). */
    unsigned left = 2 * (row >= 6 ? 3 : row);
    if (x >= 338 && x <= 347) return left;
    if (x >= 426 && x <= 435) return left + 1;
    return miss;
}

/* The guest text routine consumes a return address and two colour arguments.
 * The caller synchronizes the guest stack and redraws its own footer next. */
static void draw_text(uint32_t string, int x, int y, int red, int green, int blue) {
    g_eax = string;
    g_edx = x;
    g_ebx = y;
    g_ecx = red;
    PUSH32(g_esp, blue);
    PUSH32(g_esp, green);
    PUSH32(g_esp, RECOMP_RETADDR);
    sub_00425F48();
}

void gp_sound_menu_draw(int x, int y) {
    if(gp_settings_available()){paint=1;return;}
    uint32_t regs[] = {g_eax,g_ecx,g_edx,g_ebx,g_esi,g_edi,g_ebp,g_cur_func};
    for (unsigned i = 0; i < 2; ++i, y += 22) {
        int selected = MEM8(0x5068f3) == GP_SOUND_SCANNER_ROW + i;
        int red = selected ? MEM16(0x52d3e2) : 128;
        int green = selected ? MEM16(0x52d3e4) : 128;
        int blue = selected ? MEM16(0x52d3e6) : 128;
        draw_text(labels[i], x + GP_SOUND_LABEL_X - (220 + GP_SOUND_VALUE_SHIFT), y, red, green, blue);
        draw_text(failed ? save_error : MEM32(0x424980 + candidate[i] * 8),
                  x + 164 - (failed ? 28 : (int)MEM32(0x424984 + candidate[i] * 8) / 2), y, 128, 128, 128);
        if (selected && (MEM8(0x5068ee) & 0x20)) {
            draw_text(0x4fbc2c, x + 118, y, 255, 255, 255);
            draw_text(0x4fbc30, x + 206, y, 255, 255, 255);
        }
    }
    g_eax=regs[0]; g_ecx=regs[1]; g_edx=regs[2]; g_ebx=regs[3];
    g_esi=regs[4]; g_edi=regs[5]; g_ebp=regs[6]; g_cur_func=regs[7];
}

/* The OEM handler still owns preview, sample clocks and its profile file.
 * Snapshot accepted volume/mode changes so Back retains them as on GP2. */
void gp_sound_menu_overlay(int width,int height){
    if(!paint)return;
    paint=0;
    memcpy(hle_ptr(0x52d8ac),hle_ptr(0x504fec),6);
    static const char *const names[]={"Music","Music volume","SFX volume","Reverb","Sample rate","Sound mode","Reduced Scanner Noise","Remastered Sound"};
    gp_settings_panel(width,height);
    gp_settings_title("SOUND SETUP",48,0xffffffff);
    int hot=MEM8(0x5068f3);
    for(int i=0;i<8;i++){
        int row=i>=6?GP_SOUND_SCANNER_ROW+i-6:i;
        unsigned c=hot==row?GP_INK_HOT:GP_INK;
        int y=76+i*16;
        gp_settings_text(names[i],190,y,12,c);
        gp_settings_arrow(342,y,0,c);gp_settings_arrow(442,y,1,c);
        if(i==1||i==2){
            int n=MEM8(i==1?0x504ff0:0x504fef);
            for(int k=0;k<9;k++)gp_settings_box(361+8*k,y+3,4,7,k<n?GP_INK_HOT:GP_INK_DIM);
        }else{
            const char *value;
            if(i==4)value=MEM8(0x504fee)==2?"11,025 Hz":"22,050 Hz";
            else if(i==5){int mode=MEM8(0x504ff1);static const char *const modes[]={"Mono","Stereo","Q-Sound","Dolby"};value=mode>=4 && mode<=7?modes[mode-4]:"?";}
            else value=(i>=6?candidate[i-6]:MEM8(i==0?0x504fec:0x504fed))?"On":"Off";
            gp_settings_text(value,361,y,12,c);
        }
    }
    gp_settings_text("Back",76,226,12,hot==6||hot==7?GP_INK_HOT:GP_INK);
    if(failed)gp_settings_center("Save failed",256,210,12,GP_INK_HOT);
    float x,y;unsigned buttons;if(gp_settings_pointer(&x,&y,&buttons))gp_settings_cursor(x,y);
}
