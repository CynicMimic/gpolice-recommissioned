#include "control_menu.h"
#include "settings_ui.h"
#include "input_host.h"
#include "bindings.h"
#include "config_store.h"
#include "keyboard_config.h"
#include "win32hle.h"
#include "render/native_render.h"
#include "render/engine_geometry.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { KEY, MOUSE, PAD, TOP=GP_LIST_Y, HEIGHT=GP_LIST_PITCH, VISIBLE=GP_LIST_VISIBLE, FIRST=2 };
enum { TEXT=0xd1dddfff, HOT=0xffd99cff, BLUE=0xa3c8dcff };
typedef struct {const char *label,*section,*key;int min,max,step;} Option;
static const Option mouse_options[]={
    {"Mouse input","Mouse","Enabled",0,1,1},{"Capture flight mouse","Mouse","CaptureFlightMouse",0,1,1},
    {"Mouse buttons","Mouse","Buttons",0,1,1},{"Invert mouse Y","Mouse","InvertY",0,1,1},
    {"Sensitivity X","Mouse","SensitivityX",1,400,5},{"Sensitivity Y","Mouse","SensitivityY",1,400,5},
    {"Wheel interval (ms)","Mouse","WheelStepMilliseconds",60,500,10},
    {"Strafing","Strafe","Enabled",0,1,1}
};
static const Option pad_options[]={
    {"Device","Controller","Device",0,0,0},{"Layout","Controller","Profile",0,0,0},
    {"Gamepad input","Controller","Enabled",0,1,1},{"Invert pitch","Controller","InvertPitch",0,1,1},
    {"Vibration","Controller","Vibration",0,1,1},
    {"Force feedback","Controller","ForceFeedback",0,1,1},
    {"Force strength (%)","Controller","ForceStrengthPercent",0,100,5},
    {"Stick dead zone","Controller","StickDeadzone",0,30000,256},
    {"Look speed","Controller","StickCountsPerSecond",50,2000,50}
};
static const char *const profiles[]={"modern","weapons-of-justice","weapons-of-justice-analog2","custom"};
static const char *const layouts[]={"Modern / editable","Weapons of Justice","WoJ Analog 2","Legacy custom"};
static struct {
    char path[4096],notice[256];
    GPMouseMenuApply apply;
    GPConfig opened,draft,defaults;
    int active,page,row,column,first,capture,release,seen,focus,drag,inside,hover,hover_col,pointer_mode,keys_edited;
    unsigned gen,mouse;uint8_t held[256];
    SDL_atomic_t wheel,left_press;
    float x,y;
    GPPadDevice *devices;int device_count,capacity;
    uint32_t refresh;
} ui;
static int clamp(int value,int min,int max){return value<min?min:value>max?max:value;}
static int option_count(void){return ui.page?sizeof pad_options/sizeof *pad_options:sizeof mouse_options/sizeof *mouse_options;}
static int debug_heading(void){return FIRST+option_count()+GP_FreeCamera-!ui.page;}
static int total(void){return option_count()+GP_ACTION_COUNT+1-!ui.page;}
static int footer(void){return FIRST+total();}
static int action_at(int row) {
    int index=row-FIRST;
    if(!ui.page) {
        /* The secondary trigger is a gamepad-only action. */
        if(index<GP_FireSecondary)return index;
        if(index<GP_FireSecondary+option_count())return -1;
        ++index;
    }
    return index-option_count()-(row>debug_heading());
}
static const Option *option_at(int row){return ui.page?&pad_options[row-FIRST]:&mouse_options[row-FIRST-GP_FireSecondary];}
static int profile_index(void){
    const char *p=gp_config_string(&ui.draft,"Controller","Profile");
    for(int i=0;i<4;i++)if(!strcmp(p,profiles[i]))return i;
    return 0;
}
static int event_watch(void *unused,SDL_Event *event){
    (void)unused;
    if(event->type==SDL_MOUSEBUTTONDOWN && event->button.button==SDL_BUTTON_LEFT)SDL_AtomicSet(&ui.left_press,1);
    if(event->type==SDL_MOUSEWHEEL)
        SDL_AtomicAdd(&ui.wheel,event->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-event->wheel.y:event->wheel.y);
    return 1;
}
static void refresh_devices(void) {
    int count=gp_pad_devices(NULL,0);
    if(count>ui.capacity) {
        GPPadDevice *p=realloc(ui.devices,(size_t)count*sizeof *p);
        if(!p)return;
        ui.devices=p;ui.capacity=count;
    }
    ui.device_count=clamp(gp_pad_devices(ui.devices,ui.capacity),0,ui.capacity);
    gp_pad_preview(gp_config_string(&ui.draft,"Controller","Device"));
    ui.refresh=SDL_GetTicks();
}
static int selected_device(void) {
    const char *id=gp_config_string(&ui.draft,"Controller","Device");
    if(!strcmp(id,"auto"))return -1;
    for(int i=0;i<ui.device_count;i++)if(!strcmp(ui.devices[i].id,id))return i;
    return -2;
}
static void numeric(const char *section,const char *key,int value) {
    char text[20];snprintf(text,sizeof text,"%d",value);
    gp_config_set(&ui.draft,section,key,text,NULL,0);
}
static void change_option(int row,int direction) {
    const Option *o=option_at(row);
    if(ui.page && row==FIRST){
        int from=selected_device(),next=clamp(from+direction,-1,ui.device_count-1);
        if(from==-2)next=-1;
        gp_config_set(&ui.draft,o->section,o->key,next<0?"auto":ui.devices[next].id,NULL,0);
        refresh_devices();return;
    }
    if(ui.page && row==FIRST+1){
        gp_config_set(&ui.draft,o->section,o->key,profiles[clamp(profile_index()+direction,0,3)],NULL,0);
        return;
    }
    int value=gp_config_int(&ui.draft,o->section,o->key);
    numeric(o->section,o->key,clamp(value+direction*o->step,o->min,o->max));
}
static int key_token(unsigned scan,char *out,size_t size) {
    if(scan && scan<224 && MEM32(0x504d40)==0x504aea)for(unsigned i=0;i<119;i++) {
        uint32_t entry=0x504aea+i*5,address;
        if(MEM8(entry+4)!=scan)continue;
        memcpy(&address,hle_ptr(entry),4);if(!address)continue;
        const char *p=hle_ptr(address);p+=strspn(p," \t");size_t n=strcspn(p," \t\r\n");
        if(n<size && n>4 && !strncmp(p,"KEY_",4)){memcpy(out,p,n);out[n]=0;return 1;}
    }
    snprintf(out,size,"KEY_NONE");return !scan || scan==255;
}
static const char *section(int a,int col) {
    if(col==PAD)return "PadMap";
    if(a>=GP_Pause && a<GP_FreeCamera)return col==KEY?"MenuKey":"MenuMouse";
    if(col==MOUSE)return a<GP_Pause?"MouseBindings":"DebugMouse";
    if(a>=GP_FreeCamera)return "DebugKey";
    return a<GP_StrafeLeft?"Keyboard":"Strafe";
}
static const char *field(int a,int col){return col==KEY && a<GP_Pause?gp_actions[a].keyboard:gp_actions[a].name;}
static const char *binding(const GPConfig *c,int a,int col){return gp_config_string(c,section(a,col),field(a,col));}
static void put_binding(int a,int col,const char *value){
    gp_config_set(&ui.draft,section(a,col),field(a,col),value,NULL,0);
    if(col==KEY && a<GP_Pause)ui.keys_edited=1;
}
static int key_number(const GPConfig *c,int a) {
    const char *v=binding(c,a,KEY);
    if(a>=GP_Pause)return atoi(v);
    if(!strcmp(v,"KEY_NONE"))return 0;
    if(MEM32(0x504d40)!=0x504aea)return 0;
    for(int i=0;i<119;i++){
        uint32_t addr;memcpy(&addr,hle_ptr(0x504aea+5*i),4);
        if(!addr)continue;
        const char *p=hle_ptr(addr);p+=strspn(p," \t");
        size_t n=strcspn(p," \t\r\n");if(strlen(v)==n && !strncmp(p,v,n))return MEM8(0x504aea+i*5+4);
    }
    return 0;
}
static int scope(int a) {
    if(a==GP_SkipMovie)return 1;
    if(a>=GP_MenuUp && a<=GP_PageDown)return 2;
    if(a>=GP_CamForward && a<=GP_CamBoost)return 3;
    if(a>=GP_DemoView)return 4;
    if(a==GP_Weapons || a==GP_Levels || a==GP_DemoBrowser)return 5;
    return 0;
}
static void assign(int a,int col,int code) {
    char value[64];
    if(col==KEY && a<GP_Pause) {
        if(!key_token(code,value,sizeof value) || code==1 || code==28 || code==156) {
            snprintf(ui.notice,sizeof ui.notice,"Choose another key for this flight action.");return;
        }
    } else snprintf(value,sizeof value,"%d",code);
    if(code)for(int i=0;i<GP_ACTION_COUNT;i++){
        if(i==a || scope(i)!=scope(a) || (col!=PAD && i==GP_FireSecondary))continue;
        int other=col==KEY?key_number(&ui.draft,i):atoi(binding(&ui.draft,i,col));
        if(other==code)put_binding(i,col,col==KEY && i<GP_Pause?"KEY_NONE":"0");
    }
    put_binding(a,col,value);
}
static void import_keyboard(void) {
    if(gp_config_int(&ui.opened,"Controls","ApplyKeyboard") || MEM32(0x5009b4)!=0x50097c)return;
    for(int a=0;a<GP_StrafeLeft;a++) {
        char key[64];if(key_token(MEM32(0x50097c+4*a),key,sizeof key))
            gp_config_set(&ui.draft,"Keyboard",gp_actions[a].keyboard,key,NULL,0);
    }
}
static void defaults(void) {
    for(int row=FIRST;row<footer();row++){
        if(row==debug_heading())continue;
        int a=action_at(row);
        if(a<0){
            const Option *o=option_at(row);
            if(ui.page && row==FIRST)continue; /* Keep selected physical device. */
            gp_config_set(&ui.draft,o->section,o->key,gp_config_string(&ui.defaults,o->section,o->key),NULL,0);
        }else for(int col=ui.page?PAD:KEY;col<=(ui.page?PAD:MOUSE);col++)put_binding(a,col,binding(&ui.defaults,a,col));
    }
}
static int save(void) {
    GPConfigChange changes[GP_CONFIG_MAX_OPTIONS];size_t n=0;GPConfig merged,candidate=ui.draft;
    if(ui.keys_edited)gp_config_set(&candidate,"Controls","ApplyKeyboard","true",NULL,0);
    else for(int a=0;a<GP_StrafeLeft;a++)
        gp_config_set(&candidate,"Keyboard",gp_actions[a].keyboard,binding(&ui.opened,a,KEY),NULL,0);
    n=gp_config_diff(&ui.opened,&candidate,changes);
    for(size_t i=0;i<n;i++)if(!strcmp(changes[i].section,"PadMap")) {
        /* Once the secondary trigger is written, the parser uses the new
         * cycling defaults. Keep the draft's actual values across reload. */
        const int weapons[]={GP_FireSecondary,GP_WeaponSelectUp,GP_WeaponSelectDown};
        for(size_t j=0;j<sizeof weapons/sizeof *weapons;j++) {
            int action=weapons[j];
            const char *value=binding(&candidate,action,PAD);
            if(!strcmp(value,binding(&ui.opened,action,PAD)))
                changes[n++]=(GPConfigChange){"PadMap",gp_actions[action].name,value};
        }
        break;
    }
    /* Legacy files inferred profile, enabled and deadzone from the presence of
     * individual Controller keys. Materialise these together on a pad edit. */
    for(size_t i=0;i<n;i++)if(!strcmp(changes[i].section,"Controller")){
        const char *const keys[]={"Profile","Enabled","StickDeadzone"};
        for(size_t j=0;j<sizeof keys/sizeof *keys;j++) {
            const char *value=gp_config_string(&candidate,"Controller",keys[j]);
            if(!strcmp(value,gp_config_string(&ui.opened,"Controller",keys[j])))
                changes[n++]=(GPConfigChange){"Controller",keys[j],value};
        }
        break;
    }
    if(gp_config_store_checked(ui.path,&ui.opened,changes,n,&merged,gp_keyboard_config_check,ui.notice,sizeof ui.notice)){
        fprintf(stderr,"[control-menu] save rejected: %s\n",ui.notice);return 0;
    }
    if(ui.apply)ui.apply(&merged,NULL);
    fprintf(stderr,"[control-menu] saved %zu changes\n",n);
    return 1;
}
static void consume(void){
    gp_input_discard_menu_events();memset(hle_ptr(0x53bd08),0,256);MEM32(0x505318)=0;
}
void gp_control_menu_configure(const char *path,GPMouseMenuApply apply) {
    snprintf(ui.path,sizeof ui.path,"%s",path?path:"");ui.apply=apply;
    gp_mouse_menu_native_pointer(*ui.path!=0);
}
int gp_control_menu_active(void){return ui.active;}
void gp_control_menu_close(void){
    if(!ui.active)return;
    gp_binding_capture_end();gp_pad_end_preview();free(ui.devices);ui.devices=NULL;ui.capacity=ui.device_count=0;
    SDL_DelEventWatch(event_watch,NULL);gp_input_menu_pointer(0);gp_render_menu_controls(0);gp_native_engine_menu_cursor(0);
    ui.active=0;
}
static void begin(void){
    gp_config_defaults(&ui.defaults);ui.opened=ui.defaults;ui.notice[0]=0;
    gp_config_read(&ui.opened,ui.path,ui.notice,sizeof ui.notice);ui.draft=ui.opened;import_keyboard();
    ui.active=ui.release=1;ui.page=ui.row=ui.first=ui.column=ui.capture=ui.seen=ui.drag=ui.keys_edited=0;
    ui.inside=ui.pointer_mode=0;ui.hover=-1;ui.mouse=0;
    gp_native_engine_menu_cursor(MEM32(0x506404));gp_render_menu_controls(1);gp_input_menu_pointer(1);
    SDL_AtomicSet(&ui.wheel,0);SDL_AtomicSet(&ui.left_press,0);SDL_AddEventWatch(event_watch,NULL);
    fprintf(stderr,"[control-menu] opened\n");
}
static void select_page(int page){
    ui.page=ui.row=page;ui.column=page?PAD:KEY;ui.first=ui.drag=0;
    if(page)refresh_devices();else gp_pad_end_preview();
}
static int hit(float x,float y) {
    if(y>=29 && y<49 && x>=38 && x<464)return x<260?0:1;
    if(y>=TOP && y<TOP+VISIBLE*HEIGHT && x>=38 && x<464){
        int row=FIRST+ui.first+(int)(y-TOP)/HEIGHT;
        return row==debug_heading()?-1:row;
    }
    if(y>=218 && y<247 && x>=38 && x<464)return x<159?footer():x<357?footer()+1:footer()+2;
    return -1;
}
static int activate(int row,int direction){
    if(row<0 || row==debug_heading())return 1;
    ui.row=row;
    if(row<FIRST){select_page(row);return 1;}
    if(row==footer() || row==footer()+2) {
        if(row==footer()+2 && !save())return 1;
        gp_control_menu_close();consume();
        /* Follow the chooser's own transition back to Options. */
        MEM32(0x506ee0)=1;MEM32(0x50691e)=4;MEM32(0x506edc)=MEM32(0x52d8c8);
        return 2;
    }
    if(row==footer()+1){defaults();return 1;}
    if(action_at(row)<0){change_option(row,direction);return 1;}
    if(ui.page && profile_index()){
        snprintf(ui.notice,sizeof ui.notice,"Choose Modern / editable in Layout to edit bindings.");return 1;
    }
    if(ui.page && !gp_pad_preview(gp_config_string(&ui.draft,"Controller","Device"))) {
        snprintf(ui.notice,sizeof ui.notice,"Connect or select a gamepad first.");return 1;
    }
    ui.capture=1;gp_binding_capture_begin(ui.page);return 1;
}
int gp_control_menu_tick(void){
    if(!*ui.path)return 0;
    if(!ui.active)begin();
    uint8_t held[256],p[256]={0};unsigned mask,generation;int focus;
    gp_input_snapshot(held,&mask,&focus,&generation);
    float x=0,y=0;unsigned buttons=0;int inside=gp_settings_pointer(&x,&y,&buttons);
    int boundary=!ui.seen || !focus || !ui.focus || generation!=ui.gen;
    int press=SDL_AtomicSet(&ui.left_press,0);
    int click=inside && (press || ((buttons&1) && !(ui.mouse&1)));
    if(!boundary)for(int i=0;i<256;i++)p[i]=held[i] && !ui.held[i];
    memcpy(ui.held,held,sizeof held);ui.seen=1;ui.focus=focus;ui.gen=generation;ui.mouse=buttons;
    int moved=inside && (!ui.inside || x!=ui.x || y!=ui.y || click);
    ui.inside=inside;ui.x=x;ui.y=y;ui.hover=inside?hit(x,y):-1;ui.hover_col=ui.page?PAD:x<346?KEY:MOUSE;
    if(moved)ui.pointer_mode=1;
    if(boundary){ui.release=1;ui.drag=ui.capture=0;gp_binding_capture_end();}
    if(ui.page && SDL_GetTicks()-ui.refresh>=500)refresh_devices();
    int wheel=SDL_AtomicSet(&ui.wheel,0);
    consume();
    if(ui.release){int any=buttons || mask;for(int i=0;i<256;i++)any|=held[i];if(focus && !any)ui.release=0;return 1;}
    if(ui.capture) {
        int key,mouse,pad;
        if(gp_binding_capture_read(&key,&mouse,&pad)) {
            int modal_click=mouse==1 && inside && y>=215 && y<241;
            int clear=key==14 || (modal_click && x>=277 && x<=392);
            if(modal_click && x>=140 && x<=216)key=1;
            if(key!=1 && !clear && ui.page && !pad)return 1;
            if(!ui.page && !clear)ui.column=key?KEY:MOUSE;
            if(key!=1)assign(action_at(ui.row),ui.column,clear?0:ui.page?pad:ui.column==KEY?key:mouse);
            gp_binding_capture_end();ui.capture=0;ui.release=1;
        }
        return 1;
    }
    if(*ui.notice){if(click || p[1] || p[28] || p[156])ui.notice[0]=0;return 1;}
    if(p[1])return activate(footer(),0);
    int nav=p[200]||p[208]||p[15]||p[201]||p[209]||p[199]||p[207];
    if(nav){
        int end=footer()+2;
        if(p[200])ui.row=clamp(ui.row-1,0,end);
        if(p[208] || p[15])ui.row=clamp(ui.row+1,0,end);
        if(p[201])ui.row=clamp(ui.row-VISIBLE,0,end);
        if(p[209])ui.row=clamp(ui.row+VISIBLE,0,end);
        if(p[199])ui.row=0;
        if(p[207])ui.row=end;
        if(ui.row==debug_heading())ui.row+=p[200]||p[201]?-1:1;
        if(ui.row>=FIRST && ui.row<footer())ui.first=clamp(ui.first,ui.row-FIRST-VISIBLE+1,ui.row-FIRST);
    }
    int dir=p[205]-p[203];
    if(gp_menu_uses_gamepad() || nav || dir || p[28] || p[156])ui.pointer_mode=0;
    if(dir){
        if(ui.row<FIRST)select_page(dir>0);
        else if(ui.row<footer() && action_at(ui.row)<0)change_option(ui.row,dir);
        else if(!ui.page)ui.column=dir>0?MOUSE:KEY;
    }
    if(p[211] && ui.row>=FIRST && ui.row<footer() && action_at(ui.row)>=0)assign(action_at(ui.row),ui.column,0);
    if(p[28] || p[156])return activate(ui.row,1);
    if(wheel)ui.first=clamp(ui.first-wheel*2,0,total()-VISIBLE);
    if(click && x>=462 && x<=476 && y>=TOP && y<TOP+VISIBLE*HEIGHT)ui.drag=1;
    if(!(buttons&1))ui.drag=0;
    if(ui.drag)ui.first=gp_settings_scroll_to(y,TOP,VISIBLE*HEIGHT,total(),VISIBLE);
    ui.first=clamp(ui.first,0,total()-VISIBLE);
    if(click && !ui.drag && ui.hover>=0){
        ui.column=ui.hover_col;
        return activate(ui.hover,x<284?-1:1);
    }
    return 1;
}
static void option_label(int row,char *out,size_t size) {
    const Option *o=option_at(row);
    if(ui.page && row==FIRST){
        int at=selected_device();
        if(at==-2)snprintf(out,size,"Disconnected");
        else if(at>=0)snprintf(out,size,"%d. %.27s",at+1,ui.devices[at].name);
        else {
            int chosen=gp_pad_preview_instance();
            const char *name=NULL;
            for(int i=0;i<ui.device_count;i++)if(ui.devices[i].instance==chosen)name=ui.devices[i].name;
            snprintf(out,size,"Auto: %.23s",name?name:"no gamepad");
        }
    } else if(ui.page && row==FIRST+1)snprintf(out,size,"%s",layouts[profile_index()]);
    else if(o->max==1)snprintf(out,size,"%s",gp_config_int(&ui.draft,o->section,o->key)?"On":"Off");
    else snprintf(out,size,"%d",gp_config_int(&ui.draft,o->section,o->key));
}
static void binding_label(int a,int col,char *out,size_t size) {
    int v=atoi(binding(&ui.draft,a,col));
    if(col==PAD)gp_pad_label(v,out,size);
    else if(col==MOUSE)gp_mouse_label(v,out,size);
    else {
        int scan=gp_sdl_scancode(key_number(&ui.draft,a));
        snprintf(out,size,"%s",scan>0?SDL_GetScancodeName(scan):"");
    }
}
int gp_control_menu_draw(int width,int height){
    if(!ui.active)return 1;
    if(!gp_settings_panel(width,height))return 0;
    int hot=ui.pointer_mode?ui.hover:ui.row;
    gp_settings_title("CONTROLS",ui.capture?24:9,0xffffffff);
    if(ui.capture){
        gp_settings_center(gp_actions[action_at(ui.row)].label,256,72,13,GP_INK_HOT);
        gp_settings_center(ui.page?"Press a button or move an axis":"Press a key, mouse button or scroll",256,109,12,GP_INK);
        gp_settings_center("Esc cancels     Backspace clears",256,143,12,GP_INK);
        gp_settings_text("Cancel",148,221,12,GP_INK);
        gp_settings_text("Clear binding",284,221,12,GP_INK);
    }else if(*ui.notice){
        gp_settings_center(ui.notice,256,109,11,GP_INK_HOT);
        gp_settings_center("Back",256,221,12,GP_INK);
    }else{
        gp_settings_text("Mouse and keyboard",72,33,12,hot==0?GP_INK_HOT:ui.page?GP_INK_DIM:GP_INK);
        gp_settings_text("Gamepad",325,33,12,hot==1?GP_INK_HOT:ui.page?GP_INK:GP_INK_DIM);
        gp_settings_text(FIRST+ui.first>debug_heading()?"Debug controls":"Action",GP_CONTROL_LABEL,52,12,GP_INK_HOT);
        gp_settings_text(ui.page?"Gamepad":"Keyboard",GP_KEY_X,52,12,GP_INK_HOT);
        if(!ui.page)gp_settings_text("Mouse",GP_MOUSE_X,52,12,GP_INK_HOT);
        for(int i=0;i<VISIBLE;i++){
            int row=FIRST+ui.first+i,y=TOP+i*HEIGHT;
            if(row==debug_heading()){gp_settings_text("Debug controls",GP_CONTROL_LABEL,y,12,GP_INK_HOT);continue;}
            int a=action_at(row);
            unsigned colour=hot==row?GP_INK_HOT:GP_INK;
            if(a<0){
                char val[96];option_label(row,val,sizeof val);
                gp_settings_text(option_at(row)->label,GP_CONTROL_LABEL,y,12,colour);
                gp_settings_arrow(GP_KEY_X,y,0,colour);gp_settings_text(val,280,y,strlen(val)>24?10:12,colour);
                gp_settings_arrow(447,y,1,colour);
            }else{
                const char *name=ui.page && a==GP_Fire && gp_config_int(&ui.draft,"PadMap","FireSecondary")?"Fire cannon":gp_actions[a].label;
                gp_settings_text(name,GP_CONTROL_LABEL,y,12,colour);
                if(ui.page && profile_index()){gp_settings_text("Preset",GP_KEY_X,y,12,GP_INK_DIM);continue;}
                for(int col=ui.page?PAD:KEY;col<=(ui.page?PAD:MOUSE);++col){
                    char val[80];binding_label(a,col,val,sizeof val);
                    gp_settings_text(*val?val:"-",col==MOUSE?GP_MOUSE_X:GP_KEY_X,y,strlen(val)>15?10:12,
                        hot==row && col==(ui.pointer_mode?ui.hover_col:ui.column)?GP_INK_HOT:GP_INK);
                }
            }
        }
        gp_settings_scrollbar(TOP,HEIGHT*VISIBLE,total(),VISIBLE,ui.first);
        gp_settings_text("Cancel",49,228,12,hot==footer()?GP_INK_HOT:GP_INK);
        gp_settings_text("Restore defaults",195,228,12,hot==footer()+1?GP_INK_HOT:GP_INK);
        gp_settings_text("OK",414,228,12,hot==footer()+2?GP_INK_HOT:GP_INK);
    }
    return !ui.focus || !ui.inside || gp_settings_cursor(ui.x,ui.y);
}
