/* Included by dinput.c, which owns the SDL event watch and input mutex. */
typedef struct { SDL_GameController *mapped; SDL_Joystick *stick; } PadHandle;
static PadHandle preview;
static SDL_Joystick *raw_controller;
static char selected_device[64]="auto";
static int pad_map[GP_ACTION_COUNT],debug_key[GP_ACTION_COUNT],debug_mouse[GP_ACTION_COUNT];
static uint8_t map_blocked[GP_ACTION_COUNT],map_previous[GP_ACTION_COUNT];
static char debug_labels[GP_ACTION_COUNT][48];
const char *gp_binding_hint(enum gp_action action){return debug_labels[action];}
static unsigned wheel_at[4];
static int capture_kind,capture_key,capture_mouse;
static uint8_t capture_down[GP_PAD_MAX+1];
static int pad_axis(int value);
static int capture_pad(int reset);

static PadHandle active_handle(void) {
    return (PadHandle){controller,controller?SDL_GameControllerGetJoystick(controller):raw_controller};
}
static void close_handle(PadHandle h) {
    if(h.mapped)SDL_GameControllerClose(h.mapped);
    else if(h.stick)SDL_JoystickClose(h.stick);
}
static void device_id(int index,char id[64]) {
    SDL_JoystickGUID guid=SDL_JoystickGetDeviceGUID(index);
    char hex[33];SDL_JoystickGetGUIDString(guid,hex,sizeof hex);
    int ordinal=0;
    for(int i=0;i<index;i++) {
        SDL_JoystickGUID other=SDL_JoystickGetDeviceGUID(i);
        if(!memcmp(&guid,&other,sizeof guid))ordinal++;
    }
    snprintf(id,64,"%s-%d",hex,ordinal);
}
static int device_index(const char *id) {
    int fallback=-1;
    for(int i=0;i<SDL_NumJoysticks();i++) {
        if(!strcmp(id,"auto")) {
            if(SDL_IsGameController(i))return i;
            if(pad.force_percent && fallback<0 && SDL_JoystickGetDeviceType(i)==SDL_JOYSTICK_TYPE_FLIGHT_STICK)fallback=i;
            if(fallback<0 && SDL_JoystickGetDeviceType(i)==SDL_JOYSTICK_TYPE_GAMECONTROLLER)fallback=i;
        } else {
            char found[64];device_id(i,found);
            if(!strcmp(found,id))return i;
        }
    }
    return fallback;
}
static PadHandle open_handle(int index) {
    PadHandle h={0};
    if(index<0)return h;
    if(SDL_IsGameController(index))h.mapped=SDL_GameControllerOpen(index);
    h.stick=h.mapped?SDL_GameControllerGetJoystick(h.mapped):SDL_JoystickOpen(index);
    return h;
}
int gp_pad_devices(GPPadDevice *out,int size) {
    SDL_LockMutex(input_mutex);
    int n=SDL_NumJoysticks();
    for(int i=0;i<n && i<size;i++) {
        device_id(i,out[i].id);
        const char *name=SDL_JoystickNameForIndex(i);
        out[i].instance=SDL_JoystickGetDeviceInstanceID(i);
        snprintf(out[i].name,sizeof out[i].name,"%s",name?name:"Gamepad");
    }
    SDL_UnlockMutex(input_mutex);
    return n<0?0:n;
}
int gp_pad_preview(const char *id) {
    SDL_LockMutex(input_mutex);
    int index=device_index(id);
    if(index<0 || !preview.stick || SDL_JoystickInstanceID(preview.stick)!=SDL_JoystickGetDeviceInstanceID(index)) {
        close_handle(preview);preview=open_handle(index);
        if(capture_kind==2)capture_pad(1);
    }
    int connected=preview.stick!=NULL;
    SDL_UnlockMutex(input_mutex);
    return connected;
}
int gp_pad_preview_instance(void) {
    SDL_LockMutex(input_mutex);
    int id=preview.stick?SDL_JoystickInstanceID(preview.stick):-1;
    SDL_UnlockMutex(input_mutex);return id;
}
void gp_pad_end_preview(void) {
    SDL_LockMutex(input_mutex);close_handle(preview);preview=(PadHandle){0};SDL_UnlockMutex(input_mutex);
}
/* A half-axis has the same positive magnitude as a held button. Steering
 * consumes that magnitude; digital actions consume a threshold crossing. */
static int pad_value(PadHandle h,int code) {
    if(!h.stick || !code)return 0;
    if(code>=GP_RAW_HAT) {
        int dir=code-GP_RAW_HAT;
        return SDL_JoystickGetHat(h.stick,dir/4)&(1<<(dir%4))?32767:0;
    }
    if(code>=GP_RAW_BUTTON && code<GP_RAW_AXIS)
        return SDL_JoystickGetButton(h.stick,code-GP_RAW_BUTTON)?32767:0;
    int value;
    if(code>=GP_RAW_AXIS)value=SDL_JoystickGetAxis(h.stick,(code-GP_RAW_AXIS)/2);
    else if(!h.mapped) {
        /* SDL has no database entry. Prefer a hardware hat for D-pad and
         * use conventional stick/button order until the player teaches it. */
        if(code>=12 && code<=15 && SDL_JoystickNumHats(h.stick)>0) {
            static const int directions[]={SDL_HAT_UP,SDL_HAT_DOWN,SDL_HAT_LEFT,SDL_HAT_RIGHT};
            return SDL_JoystickGetHat(h.stick,0)&directions[code-12]?32767:0;
        }
        if(code<GP_PAD_AXIS)return code<=SDL_JoystickNumButtons(h.stick) && SDL_JoystickGetButton(h.stick,code-1)?32767:0;
        int axis=(code-GP_PAD_AXIS)/2;
        if(axis>=SDL_JoystickNumAxes(h.stick))return 0;
        value=SDL_JoystickGetAxis(h.stick,axis);
    }
    else if(code<GP_PAD_AXIS)return SDL_GameControllerGetButton(h.mapped,code-1)?32767:0;
    else value=SDL_GameControllerGetAxis(h.mapped,(code-GP_PAD_AXIS)/2);
    value=code%2?value:-value;
    return value>0?value:0;
}
static int action_value(int action) {
    int code=pad_map[action];
    int value=pad_value(active_handle(),code);
    if(code==73 || code==75)value=value>16000?32767:0;
    else value=pad_axis(value);
    if(!value)map_blocked[action]=0;
    return map_blocked[action]?0:value;
}
static unsigned menu_stick_blocked;
static void rearm_map(void) {
    menu_stick_blocked=0;
    for(int direction=0;direction<4;direction++)
        if(pad_value(active_handle(),GP_PAD_AXIS+direction)>16000)menu_stick_blocked |= 1u<<direction;
    memset(map_blocked,1,sizeof map_blocked);
    memset(map_previous,0,sizeof map_previous);
    for(int a=0;a<GP_ACTION_COUNT;a++)action_value(a);
}
static void capture_range(int first,int count,int reset,int *found) {
    for(int i=first;i<first+count && i<=GP_PAD_MAX;i++) {
        int value=pad_value(preview,i);
        if(!reset && !*found && value>18000 && !capture_down[i])*found=i;
        if(reset || value<9000 || value>18000)capture_down[i]=value>=9000;
    }
}
static int capture_pad(int reset) {
    int found=0;
    if(!preview.stick || !SDL_JoystickGetAttached(preview.stick))return 0;
    if(preview.mapped) {
        capture_range(1,SDL_CONTROLLER_BUTTON_MAX,reset,&found);
        capture_range(GP_PAD_AXIS,2*SDL_CONTROLLER_AXIS_MAX,reset,&found);
    }
    capture_range(GP_RAW_BUTTON,SDL_JoystickNumButtons(preview.stick),reset,&found);
    capture_range(GP_RAW_HAT,4*SDL_JoystickNumHats(preview.stick),reset,&found);
    capture_range(GP_RAW_AXIS,2*SDL_JoystickNumAxes(preview.stick),reset,&found);
    return found;
}
void gp_binding_capture_begin(int gamepad) {
    SDL_LockMutex(input_mutex);
    capture_kind=gamepad?2:1;capture_mouse=capture_key=0;
    if(gamepad)capture_pad(1);
    SDL_UnlockMutex(input_mutex);
}
int gp_binding_capture_read(int *key,int *mouse,int *binding) {
    SDL_LockMutex(input_mutex);
    *key=capture_key;*mouse=capture_mouse;*binding=capture_kind==2?capture_pad(0):0;
    capture_key=capture_mouse=0;
    SDL_UnlockMutex(input_mutex);
    return *key || *mouse || *binding;
}
void gp_binding_capture_end(void) {
    SDL_LockMutex(input_mutex);capture_kind=capture_key=capture_mouse=0;SDL_UnlockMutex(input_mutex);
}
static int mouse_or_key(int a) {
    int key=debug_key[a],mouse=debug_mouse[a];
    if(a!=GP_Bloom && key && host_keys[key])return 1;
    if(mouse>=9 && mouse<=12) {
        unsigned time=wheel_at[mouse-9];
        if(time && SDL_GetTicks()-time<50)return 1;
    } else if(mouse && host_buttons[(mouse>12?mouse-4:mouse)-1])return 1;
    return 0;
}
static int debug_pressed(int a) {
    return mouse_or_key(a) || (pad.enabled && pad_map[a] && action_value(a)>0);
}
void gp_input_debug_keys(uint8_t keys[256],int menu) {
    SDL_LockMutex(input_mutex);
    for(int a=GP_FreeCamera;a<GP_ACTION_COUNT;a++) {
        if(menu && (a<GP_Record || a>GP_Levels))continue;
        keys[gp_actions[a].scan]=host_foreground && !native_menu_pointer && debug_pressed(a)?0x80:0;
    }
    if(!menu) {
        keys[0x36]=0;
        /* Preserve the camera's all-keys-released gate when canonical tool
         * slots replace a held physical flight key, e.g. W with blank camera forward. */
        for(unsigned i=0;i<255;i++)if(host_keys[i]){keys[255]=0x80;break;}
    } /* The camera uses one configurable boost action. */
    SDL_UnlockMutex(input_mutex);
}
int gp_input_bloom_down(void) {
    if(!input_mutex)return 0;
    SDL_LockMutex(input_mutex);
    int down=host_foreground && !native_menu_pointer && debug_pressed(GP_Bloom);
    SDL_UnlockMutex(input_mutex);
    return down;
}
