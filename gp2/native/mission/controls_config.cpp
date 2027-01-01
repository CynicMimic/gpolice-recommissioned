#include "controls_config.hpp"
#include "display_config.hpp"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>

namespace woj::controls {
namespace {
std::string lower(std::string_view text) {
    std::string out(text);
    for(auto& c:out)c=char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}
std::string upper(std::string_view text) {
    std::string out(text);
    for(auto& c:out)c=char(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

constexpr ActionInfo actions[action_count]={
    {"Pitch_Down","PitchDown","Pitch down"},
    {"Pitch_Up","PitchUp","Pitch up"},
    {"Left","TurnLeft","Turn left"},
    {"Right","TurnRight","Turn right"},
    {"Fire","Fire","Fire cannon"},
    {"Fire_Secondary","FireSecondary","Fire secondary"},
    {"Increase_Thrust","IncreaseThrust","Forward thrust"},
    {"Decrease_Thrust","DecreaseThrust","Reverse thrust"},
    {"Hover_Up","HoverUp","Hover up"},
    {"Hover_Down","HoverDown","Hover down"},
    {"Change_View","ChangeView","Change view"},
    {"Weapon_Select_Up","WeaponSelectUp","Next secondary"},
    {"Weapon_Select_Down","WeaponSelectDown","Previous secondary"},
    {"Strafe_Left","StrafeLeft","Strafe left"},
    {"Strafe_Right","StrafeRight","Strafe right"},
    {"Pause","Pause","Pause"},
    {"Confirm","Confirm","Confirm"},
    {"Back","Back","Back"},
    {"Restart","Restart","Restart"},
    {"Quit","Quit","Quit"},
    {"SaveGame","SaveGame","Save game"},{"LoadGame","LoadGame","Load game"},
    {"FreeCamera","FreeCamera","Free camera"},{"TimeStop","TimeStop","Time-stop"},{"HUD","HUD","Toggle HUD"},
    {"Shadows","Shadows","Toggle shadows"},{"Bloom","Bloom","Toggle bloom"},
    {"Slower","Slower","Camera slower"},{"Faster","Faster","Camera faster"},
    {"CamForward","CamForward","Camera forward"},{"CamBackward","CamBackward","Camera backward"},
    {"CamLeft","CamLeft","Camera left"},{"CamRight","CamRight","Camera right"},
    {"CamUp","CamUp","Camera rise"},{"CamDown","CamDown","Camera descend"},{"CamBoost","CamBoost","Camera boost"},
    {"FOV10","FOV10","FOV 10"},{"FOV20","FOV20","FOV 20"},{"FOV30","FOV30","FOV 30"},{"FOV40","FOV40","FOV 40"},
    {"FOV50","FOV50","FOV 50"},{"FOV60","FOV60","FOV 60"},{"FOV70","FOV70","FOV 70"},{"FOV80","FOV80","FOV 80"},
    {"FOV90","FOV90","FOV 90"},{"FOV100","FOV100","FOV 100"},{"FOV110","FOV110","FOV 110"},{"FOV120","FOV120","FOV 120"},
    {"Record","Record","Record demo"},{"DemoBrowser","DemoBrowser","Demo browser"},
    {"Weapons","Weapons","Weapons editor"},{"Levels","Levels","Mission selection"},
    {"DemoView","DemoView","Cycle demo view"},{"DemoPause","DemoPause","Demo play / pause"},
    {"DemoBar","DemoBar","Show demo bar"},{"DemoBack","DemoBack","Seek backward"},
    {"DemoForward","DemoForward","Seek forward"},{"DemoStart","DemoStart","Seek to start"},
    {"DemoEnd","DemoEnd","Seek to end"},{"DemoPointer","DemoPointer","Demo pointer"},
    {"QuickSave","QuickSave","Quicksave"},{"QuickLoad","QuickLoad","Quickload"},
};
// The first game's keys with no action in this game. A copied first-game
// [Keyboard], [MouseBindings] or [PadMap] line is reported and ignored.
constexpr const char* first_game_only[]={"Airbrake","Scan","FreeCamera"};

struct Token { const char* name; SDL_Scancode code; const char* label; };
// The first game's KEY_ names (its original 119-entry table), for the keys
// this port can read. Labels are what the panels show.
const Token tokens[]={
    {"KEY_ESC",SDL_SCANCODE_ESCAPE,"Esc"},{"KEY_1",SDL_SCANCODE_1,"1"},{"KEY_2",SDL_SCANCODE_2,"2"},
    {"KEY_3",SDL_SCANCODE_3,"3"},{"KEY_4",SDL_SCANCODE_4,"4"},{"KEY_5",SDL_SCANCODE_5,"5"},
    {"KEY_6",SDL_SCANCODE_6,"6"},{"KEY_7",SDL_SCANCODE_7,"7"},{"KEY_8",SDL_SCANCODE_8,"8"},
    {"KEY_9",SDL_SCANCODE_9,"9"},{"KEY_0",SDL_SCANCODE_0,"0"},{"KEY_MINUS",SDL_SCANCODE_MINUS,"-"},
    {"KEY_EQUALS",SDL_SCANCODE_EQUALS,"="},{"KEY_BACKSPACE",SDL_SCANCODE_BACKSPACE,"Backspace"},
    {"KEY_TAB",SDL_SCANCODE_TAB,"Tab"},{"KEY_Q",SDL_SCANCODE_Q,"Q"},{"KEY_W",SDL_SCANCODE_W,"W"},
    {"KEY_E",SDL_SCANCODE_E,"E"},{"KEY_R",SDL_SCANCODE_R,"R"},{"KEY_T",SDL_SCANCODE_T,"T"},
    {"KEY_Y",SDL_SCANCODE_Y,"Y"},{"KEY_U",SDL_SCANCODE_U,"U"},{"KEY_I",SDL_SCANCODE_I,"I"},
    {"KEY_O",SDL_SCANCODE_O,"O"},{"KEY_P",SDL_SCANCODE_P,"P"},{"KEY_L_BRACKET",SDL_SCANCODE_LEFTBRACKET,"["},
    {"KEY_R_BRACKET",SDL_SCANCODE_RIGHTBRACKET,"]"},{"KEY_ENTER",SDL_SCANCODE_RETURN,"Enter"},
    {"KEY_L_CTRL",SDL_SCANCODE_LCTRL,"Left Ctrl"},{"KEY_A",SDL_SCANCODE_A,"A"},{"KEY_S",SDL_SCANCODE_S,"S"},
    {"KEY_D",SDL_SCANCODE_D,"D"},{"KEY_F",SDL_SCANCODE_F,"F"},{"KEY_G",SDL_SCANCODE_G,"G"},
    {"KEY_H",SDL_SCANCODE_H,"H"},{"KEY_J",SDL_SCANCODE_J,"J"},{"KEY_K",SDL_SCANCODE_K,"K"},
    {"KEY_L",SDL_SCANCODE_L,"L"},{"KEY_SEMICOLON",SDL_SCANCODE_SEMICOLON,";"},
    {"KEY_APOSTROPHE",SDL_SCANCODE_APOSTROPHE,"'"},{"KEY_GRAVE",SDL_SCANCODE_GRAVE,"`"},
    {"KEY_L_SHIFT",SDL_SCANCODE_LSHIFT,"Left Shift"},{"KEY_BACKSLASH",SDL_SCANCODE_BACKSLASH,"\\"},
    {"KEY_Z",SDL_SCANCODE_Z,"Z"},{"KEY_X",SDL_SCANCODE_X,"X"},{"KEY_C",SDL_SCANCODE_C,"C"},
    {"KEY_V",SDL_SCANCODE_V,"V"},{"KEY_B",SDL_SCANCODE_B,"B"},{"KEY_N",SDL_SCANCODE_N,"N"},
    {"KEY_M",SDL_SCANCODE_M,"M"},{"KEY_COMMA",SDL_SCANCODE_COMMA,","},{"KEY_PERIOD",SDL_SCANCODE_PERIOD,"."},
    {"KEY_SLASH",SDL_SCANCODE_SLASH,"/"},{"KEY_R_SHIFT",SDL_SCANCODE_RSHIFT,"Right Shift"},
    {"KEY_KP_STAR",SDL_SCANCODE_KP_MULTIPLY,"Keypad *"},{"KEY_L_ALT",SDL_SCANCODE_LALT,"Left Alt"},
    {"KEY_SPACE",SDL_SCANCODE_SPACE,"Space"},{"KEY_CAPS_LOCK",SDL_SCANCODE_CAPSLOCK,"Caps Lock"},
    {"KEY_F1",SDL_SCANCODE_F1,"F1"},{"KEY_F2",SDL_SCANCODE_F2,"F2"},{"KEY_F3",SDL_SCANCODE_F3,"F3"},
    {"KEY_F4",SDL_SCANCODE_F4,"F4"},{"KEY_F5",SDL_SCANCODE_F5,"F5"},{"KEY_F6",SDL_SCANCODE_F6,"F6"},
    {"KEY_F7",SDL_SCANCODE_F7,"F7"},{"KEY_F8",SDL_SCANCODE_F8,"F8"},{"KEY_F9",SDL_SCANCODE_F9,"F9"},
    {"KEY_F10",SDL_SCANCODE_F10,"F10"},{"KEY_F12",SDL_SCANCODE_F12,"F12"},
    {"KEY_NUM_LOCK",SDL_SCANCODE_NUMLOCKCLEAR,"Num Lock"},{"KEY_KP_NUMLOCK",SDL_SCANCODE_NUMLOCKCLEAR,"Num Lock"},
    {"KEY_SCROLL_LOCK",SDL_SCANCODE_SCROLLLOCK,"Scroll Lock"},
    {"KEY_KP_7",SDL_SCANCODE_KP_7,"Keypad 7"},{"KEY_KP_8",SDL_SCANCODE_KP_8,"Keypad 8"},
    {"KEY_KP_9",SDL_SCANCODE_KP_9,"Keypad 9"},{"KEY_KP_MINUS",SDL_SCANCODE_KP_MINUS,"Keypad -"},
    {"KEY_KP_4",SDL_SCANCODE_KP_4,"Keypad 4"},{"KEY_KP_5",SDL_SCANCODE_KP_5,"Keypad 5"},
    {"KEY_KP_6",SDL_SCANCODE_KP_6,"Keypad 6"},{"KEY_KP_PLUS",SDL_SCANCODE_KP_PLUS,"Keypad +"},
    {"KEY_KP_1",SDL_SCANCODE_KP_1,"Keypad 1"},{"KEY_KP_2",SDL_SCANCODE_KP_2,"Keypad 2"},
    {"KEY_KP_3",SDL_SCANCODE_KP_3,"Keypad 3"},{"KEY_KP_0",SDL_SCANCODE_KP_0,"Keypad 0"},
    {"KEY_KP_DOT",SDL_SCANCODE_KP_PERIOD,"Keypad ."},{"KEY_KP_ENTER",SDL_SCANCODE_KP_ENTER,"Keypad Enter"},
    {"KEY_R_CTRL",SDL_SCANCODE_RCTRL,"Right Ctrl"},{"KEY_KP_SLASH",SDL_SCANCODE_KP_DIVIDE,"Keypad /"},
    {"KEY_R_ALT",SDL_SCANCODE_RALT,"Right Alt"},{"KEY_HOME",SDL_SCANCODE_HOME,"Home"},
    {"KEY_UP",SDL_SCANCODE_UP,"Up"},{"KEY_PGUP",SDL_SCANCODE_PAGEUP,"Page Up"},
    {"KEY_LEFT",SDL_SCANCODE_LEFT,"Left"},{"KEY_RIGHT",SDL_SCANCODE_RIGHT,"Right"},
    {"KEY_END",SDL_SCANCODE_END,"End"},{"KEY_DOWN",SDL_SCANCODE_DOWN,"Down"},
    {"KEY_PGDN",SDL_SCANCODE_PAGEDOWN,"Page Down"},{"KEY_INSERT",SDL_SCANCODE_INSERT,"Insert"},
    {"KEY_DELETE",SDL_SCANCODE_DELETE,"Delete"},
};

Settings make_defaults() {
    Settings s;
    auto set=[&](Action a,SDL_Scancode key,int mouse,int pad){s.bindings[a]={key,mouse,pad};};
    // The first game's defaults (its CONTROL-SETUP.md and GPoliceNative.ini).
    set(PitchDown,SDL_SCANCODE_DOWN,0,70);       // right stick forward lowers the nose
    set(PitchUp,SDL_SCANCODE_UP,0,71);
    set(TurnLeft,SDL_SCANCODE_A,0,68);
    set(TurnRight,SDL_SCANCODE_D,0,69);
    set(Fire,SDL_SCANCODE_F,1,75);               // F, left click, RT
    set(FireSecondary,SDL_SCANCODE_G,2,73);      // G, right click, LT
    set(IncreaseThrust,SDL_SCANCODE_W,0,66);     // left stick forward
    set(DecreaseThrust,SDL_SCANCODE_S,0,67);
    set(HoverUp,SDL_SCANCODE_SPACE,0,12);        // D-pad up
    set(HoverDown,SDL_SCANCODE_LCTRL,0,13);      // D-pad down
    set(ChangeView,SDL_SCANCODE_C,0,5);          // Back
    set(WeaponSelectUp,SDL_SCANCODE_V,9,15);     // V, wheel up, D-pad right
    set(WeaponSelectDown,SDL_SCANCODE_UNKNOWN,10,14); // wheel down, D-pad left
    set(StrafeLeft,SDL_SCANCODE_Q,0,10);         // LB
    set(StrafeRight,SDL_SCANCODE_E,0,11);        // RB
    set(Pause,SDL_SCANCODE_ESCAPE,0,7);          // Start
    set(Confirm,SDL_SCANCODE_RETURN,1,1);        // A
    set(Back,SDL_SCANCODE_ESCAPE,0,2);           // B
    set(Restart,SDL_SCANCODE_R,0,4);             // Y
    set(Quit,SDL_SCANCODE_Q,0,5);               // Back, on the pause panel
    set(SaveGame,SDL_SCANCODE_F6,0,10);
    set(LoadGame,SDL_SCANCODE_F9,0,11);
    set(QuickSave,s.bindings[SaveGame].key,0,0);
    set(QuickLoad,s.bindings[LoadGame].key,0,0);
    return s;
}

std::optional<int> number(std::string_view value,int low,int high) {
    if(value.empty() || value.size()>9 ||
       !std::all_of(value.begin(),value.end(),[](char c){return c>='0' && c<='9';}))return std::nullopt;
    const int v=std::atoi(std::string(value).c_str());
    if(v<low || v>high)return std::nullopt;
    return v;
}
std::optional<bool> boolean(std::string_view value) {
    const auto v=lower(value);
    if(v=="true" || v=="on" || v=="yes" || v=="1")return true;
    if(v=="false" || v=="off" || v=="no" || v=="0")return false;
    return std::nullopt;
}
std::optional<Action> by_name(std::string_view key,bool keyboard) {
    for(int i=0;i<action_count;++i)
        if(lower(key)==lower(keyboard?actions[i].keyboard:actions[i].binding))return Action(i);
    return std::nullopt;
}
bool first_game_key(std::string_view key) {
    for(const char* k:first_game_only)if(lower(key)==lower(k))return true;
    return false;
}
// Two actions may share an input only when they are never read together:
// flight actions with each other conflict; menu actions with each other
// conflict, except Pause and Back (Esc does both, as in the first game).
} // namespace
bool conflicting_bindings(Action a,Action b) {
    if(a==b)return false;
    // Only the corresponding campaign shortcut can safely overlap. In
    // particular the bumpers already strafe in flight on the Modern pad.
    if(a==QuickSave || a==QuickLoad || b==QuickSave || b==QuickLoad) {
        if(b==QuickSave || b==QuickLoad)std::swap(a,b);
        return !((a==QuickSave && b==SaveGame) || (a==QuickLoad && b==LoadGame));
    }
    // Debug tools form their own context, as in the first game's Control
    // Setup; the free-camera movement keys only act while the camera flies,
    // when the craft's controls are suspended.
    if((a==SaveGame || a==LoadGame || b==SaveGame || b==LoadGame) && (debug_action(a) || debug_action(b)))return true;
    if(debug_action(a) || debug_action(b))
        return debug_action(a) && debug_action(b) && camera_move_action(a)==camera_move_action(b);
    const bool fa=flight_action(a) || a==Pause, fb=flight_action(b) || b==Pause;
    const bool ma=!flight_action(a), mb=!flight_action(b);
    if((a==Pause && b==Back) || (a==Back && b==Pause))return false;
    return (fa && fb) || (ma && mb);
}

bool flight_action(Action a) {return a<flight_action_count;}
bool debug_action(Action a) {return a>=first_debug_action;}
bool camera_move_action(Action a) {return a>=CamForward && a<=CamBoost;}
int fov_degrees(Action a) {return a>=FOV10 && a<=FOV120?10*(a-FOV10+1):0;}
bool controls_key(std::string_view section,std::string_view key) {
    return lower(section)=="hud" && lower(key)=="visible";
}
const ActionInfo& info(Action a) {return actions[a];}
int mouse_code(unsigned button) {
    return button==2?3:button==3?2:button>8?int(button)+4:int(button);
}
Settings defaults() {return make_defaults();}
bool Settings::operator==(const Settings& o) const {
    if(!(vibration==o.vibration && force_feedback==o.force_feedback && force_strength==o.force_strength &&
         controller==o.controller && profile==o.profile && device==o.device && invert_pitch==o.invert_pitch &&
         deadzone==o.deadzone && counts_per_second==o.counts_per_second && mouse==o.mouse &&
         capture_flight==o.capture_flight && invert_y==o.invert_y && mouse_buttons==o.mouse_buttons &&
         sensitivity_x==o.sensitivity_x && sensitivity_y==o.sensitivity_y && wheel_step_ms==o.wheel_step_ms &&
         fov_numpad==o.fov_numpad && level_selection==o.level_selection && free_camera==o.free_camera &&
         camera_speed==o.camera_speed && camera_sensitivity==o.camera_sensitivity && camera_invert_y==o.camera_invert_y &&
         hud_visible==o.hud_visible && demo_show_controls==o.demo_show_controls))return false;
    for(int i=0;i<action_count;++i)
        if(bindings[i].key!=o.bindings[i].key || bindings[i].mouse!=o.bindings[i].mouse || bindings[i].pad!=o.bindings[i].pad)
            return false;
    return true;
}

bool controls_section(std::string_view section) {
    const auto s=lower(section);
    return s=="controller" || s=="keyboard" || s=="mouse" || s=="mousebindings" || s=="padmap" ||
           s=="debugkey" || s=="debugmouse" || s=="debug" || s=="freecamera" || s=="demo";
}

std::optional<SDL_Scancode> key_from_token(std::string_view text) {
    const auto t=upper(text);
    if(t=="KEY_NONE")return SDL_SCANCODE_UNKNOWN;
    for(const auto& k:tokens)if(t==k.name)return k.code;
    return std::nullopt;
}
std::string key_token(SDL_Scancode code) {
    if(code==SDL_SCANCODE_UNKNOWN)return "KEY_NONE";
    for(const auto& k:tokens)if(k.code==code)return k.name;
    return "KEY_NONE";
}
std::string key_label(SDL_Scancode code) {
    for(const auto& k:tokens)if(k.code==code)return k.label;
    return "";
}
std::string mouse_label(int code) {
    static const char* const names[]={"","Left click","Right click","Middle click"};
    static const char* const wheel[]={"Wheel up","Wheel down","Wheel left","Wheel right"};
    if(code>=0 && code<4)return names[code];
    if(code>=9 && code<=12)return wheel[code-9];
    return "Mouse "+std::to_string(code>12?code-4:code);
}
bool valid_pad_code(int code) {
    return (code>=0 && code<=21) || (code>=64 && code<=75) || (code>=raw_button_base && code<=pad_max);
}
std::string pad_label(int code) {
    static const char* const buttons[]={"","A","B","X","Y","Back","Guide","Start","L3","R3","LB","RB",
        "D-pad up","D-pad down","D-pad left","D-pad right","Misc","Paddle 1","Paddle 2","Paddle 3","Paddle 4","Touchpad"};
    static const char* const axes[]={"Left stick left","Left stick right","Left stick up","Left stick down",
        "Right stick left","Right stick right","Right stick up","Right stick down","LT -","LT","RT -","RT"};
    if(code>=0 && code<int(std::size(buttons)))return buttons[code];
    if(code>=pad_axis_base && code<pad_axis_base+12)return axes[code-pad_axis_base];
    if(code>=raw_hat_base && code<=pad_max) {
        static const char* directions[]={"up","right","down","left"};
        return "Hat "+std::to_string(1+(code-raw_hat_base)/4)+" "+directions[(code-raw_hat_base)%4];
    }
    if(code>=raw_axis_base && code<raw_hat_base)return "Axis "+std::to_string(1+(code-raw_axis_base)/2)+(code%2?" +":" -");
    if(code>=raw_button_base && code<raw_axis_base)return "Button "+std::to_string(1+code-raw_button_base);
    return "Button "+std::to_string(code);
}
std::string to_string(PadProfile p) {
    return p==PadProfile::modern?"modern":p==PadProfile::weapons_of_justice?"weapons-of-justice":"weapons-of-justice-analog2";
}

Parsed parse(std::string_view text) {
    Parsed out;
    out.settings=make_defaults();
    Settings& s=out.settings;
    auto problem=[&](int line,std::string message){out.problems.push_back({line,std::move(message)});};
    std::map<std::string,int> seen;
    // Which line set each action's key, mouse and pad input, for duplicate reports.
    std::array<std::array<int,3>,action_count> from{};
    for(const auto& e:display::ini_entries(text)) {
        if(controls_key(e.section,e.key)) {
            if(auto v=boolean(e.value))s.hud_visible=*v;
            else problem(e.line,"["+e.section+"] "+e.key+"="+e.value+" is not true or false; using true");
            continue;
        }
        if(!controls_section(e.section))continue;
        const auto section=lower(e.section);
        const std::string id=section+"."+lower(e.key);
        const std::string name="["+e.section+"] "+e.key+"="+e.value;
        if(const auto it=seen.find(id);it!=seen.end()) {
            problem(e.line,"duplicate ["+e.section+"] "+e.key+"; the value on line "+std::to_string(it->second)+" is used");
            continue;
        }
        seen[id]=e.line;
        auto invalid=[&](const std::string& allowed,const std::string& fallback) {
            problem(e.line,name+" is not "+allowed+"; using "+fallback);
        };
        const auto key=lower(e.key);
        if(section=="controller") {
            if(key=="enabled") {if(auto v=boolean(e.value))s.controller=*v;else invalid("true or false","true");}
            else if(key=="profile") {
                const auto v=lower(e.value);
                if(v=="modern")s.profile=PadProfile::modern;
                else if(v=="weapons-of-justice")s.profile=PadProfile::weapons_of_justice;
                else if(v=="weapons-of-justice-analog2")s.profile=PadProfile::weapons_of_justice_analog2;
                else if(v=="custom")problem(e.line,name+": the first game's older custom profile is not available here; using modern, which [PadMap] edits");
                else invalid("one of modern, weapons-of-justice, weapons-of-justice-analog2","modern");
            } else if(key=="device") {
                if(e.value.empty())invalid("auto or a device id","auto");
                else s.device=lower(e.value)=="auto"?"auto":e.value;
            }
            else if(key=="vibration") {if(auto v=boolean(e.value))s.vibration=*v;else invalid("true or false","true");}
            else if(key=="forcefeedback") {if(auto v=boolean(e.value))s.force_feedback=*v;else invalid("true or false","false");}
            else if(key=="forcestrengthpercent") {if(auto v=number(e.value,0,100))s.force_strength=*v;else invalid("a whole number from 0 to 100","50");}
            else if(key=="invertpitch") {if(auto v=boolean(e.value))s.invert_pitch=*v;else invalid("true or false","true");}
            else if(key=="stickdeadzone") {if(auto v=number(e.value,0,32000))s.deadzone=*v;else invalid("a whole number from 0 to 32000","5120");}
            else if(key=="stickcountspersecond") {if(auto v=number(e.value,1,10000))s.counts_per_second=*v;else invalid("a whole number from 1 to 10000","600");}
            else problem(e.line,"unknown setting ["+e.section+"] "+e.key+"; ignored");
            continue;
        }
        if(section=="mouse") {
            if(key=="enabled") {if(auto v=boolean(e.value))s.mouse=*v;else invalid("true or false","true");}
            else if(key=="captureflightmouse") {if(auto v=boolean(e.value))s.capture_flight=*v;else invalid("true or false","true");}
            else if(key=="inverty") {if(auto v=boolean(e.value))s.invert_y=*v;else invalid("true or false","false");}
            else if(key=="buttons") {if(auto v=boolean(e.value))s.mouse_buttons=*v;else invalid("true or false","true");}
            else if(key=="sensitivityx") {if(auto v=number(e.value,1,400))s.sensitivity_x=*v;else invalid("a whole number from 1 to 400","100");}
            else if(key=="sensitivityy") {if(auto v=number(e.value,1,400))s.sensitivity_y=*v;else invalid("a whole number from 1 to 400","100");}
            else if(key=="wheelstepmilliseconds") {if(auto v=number(e.value,60,500))s.wheel_step_ms=*v;else invalid("a whole number from 60 to 500","180");}
            else problem(e.line,"unknown setting ["+e.section+"] "+e.key+"; ignored");
            continue;
        }
        if(section=="debug") {
            if(key=="fovnumpad") {if(auto v=boolean(e.value))s.fov_numpad=*v;else invalid("true or false","true");}
            else if(key=="levelselection") {if(auto v=boolean(e.value))s.level_selection=*v;else invalid("true or false","true");}
            else problem(e.line,"unknown setting ["+e.section+"] "+e.key+"; ignored");
            continue;
        }
        if(section=="freecamera") {
            if(key=="enabled") {if(auto v=boolean(e.value))s.free_camera=*v;else invalid("true or false","true");}
            else if(key=="speed") {if(auto v=number(e.value,1000,240000))s.camera_speed=*v;else invalid("a whole number from 1000 to 240000","30000");}
            else if(key=="sensitivity") {if(auto v=number(e.value,1,400))s.camera_sensitivity=*v;else invalid("a whole number from 1 to 400","100");}
            else if(key=="inverty") {if(auto v=boolean(e.value))s.camera_invert_y=*v;else invalid("true or false","false");}
            else problem(e.line,"unknown setting ["+e.section+"] "+e.key+"; ignored");
            continue;
        }
        if(section=="demo") {
            if(key=="showcontrols") {if(auto v=boolean(e.value))s.demo_show_controls=*v;else invalid("true or false","true");}
            else problem(e.line,"unknown setting ["+e.section+"] "+e.key+"; ignored");
            continue;
        }
        const bool keyboard=section=="keyboard" || section=="debugkey";
        const auto action=by_name(e.key,section=="keyboard");
        if(action && debug_action(*action)!=(section=="debugkey" || section=="debugmouse" || (section=="padmap" && debug_action(*action)))) {
            problem(e.line,"["+e.section+"] "+e.key+": "+(debug_action(*action)?"debug tools are bound in [DebugKey] and [DebugMouse]":
                    "this section is for debug tools; bind this action in [Keyboard] or [MouseBindings]")+"; ignored");
            continue;
        }
        if(!action) {
            if(first_game_key(e.key))problem(e.line,"["+e.section+"] "+e.key+" is a first-game action with no counterpart in Weapons of Justice; ignored");
            else problem(e.line,"unknown setting ["+e.section+"] "+e.key+"; ignored");
            continue;
        }
        auto& b=s.bindings[*action];
        const int column=keyboard?0:(section=="mousebindings" || section=="debugmouse")?1:2;
        if(keyboard) {
            const auto code=key_from_token(e.value);
            if(!code) {invalid("a key name such as KEY_W, or KEY_NONE",key_token(b.key));continue;}
            if(*code==SDL_SCANCODE_F11) {problem(e.line,name+": F11 switches fullscreen and cannot be bound; using "+key_token(b.key));continue;}
            b.key=*code;
        } else if(column==1) {
            const auto code=number(e.value,0,mouse_max);
            if(!code) {invalid("a mouse code from 0 to "+std::to_string(mouse_max),std::to_string(b.mouse));continue;}
            b.mouse=*code;
        } else {
            const auto code=number(e.value,0,pad_max);
            if(!code || !valid_pad_code(*code)) {
                invalid("0, a controller button from 1 to 21, a half axis from 64 to 75 or a raw input from 256 to 2047",std::to_string(b.pad));continue;
            }
            b.pad=*code;
        }
        from[*action][column]=e.line;
    }
    // Older profiles have no quick bindings. Resolve their existing actions
    // first, so adding a shortcut never steals a flight or camera control.
    for(Action a:{QuickSave,QuickLoad})
        if(!from[a][0])s.bindings[a].key=SDL_SCANCODE_UNKNOWN;
    // One input per context: a later duplicate is unbound, as the first game
    // moves an input to the action it was last assigned to.
    for(int column=0;column<3;++column)
        for(int a=0;a<action_count;++a)
            for(int b=0;b<a;++b) {
                auto value=[&](int i)->int {
                    const auto& x=s.bindings[i];
                    return column==0?int(x.key):column==1?x.mouse:x.pad;
                };
                if(!value(a) || value(a)!=value(b) || !conflicting_bindings(Action(a),Action(b)))continue;
                // Clear whichever the file set last; a default loses to a file line.
                const int la=from[a][column],lb=from[b][column];
                const int loser=la>=lb?b:a, winner=loser==a?b:a;
                const std::string what=column==0?key_token(SDL_Scancode(value(a))):column==1?mouse_label(value(a)):pad_label(value(a));
                problem(std::max(la,lb),what+" is used by both "+actions[winner].label+" and "+actions[loser].label+
                        "; "+actions[loser].label+" loses it");
                auto& x=s.bindings[loser];
                if(column==0)x.key=SDL_SCANCODE_UNKNOWN;
                else if(column==1)x.mouse=0;
                else x.pad=0;
            }
    for(Action a:{QuickSave,QuickLoad})if(!from[a][0]) {
        auto key=s.bindings[a==QuickSave?SaveGame:LoadGame].key;
        for(int i=0;i<action_count;++i)
            if(s.bindings[i].key==key && conflicting_bindings(a,Action(i)))key=SDL_SCANCODE_UNKNOWN;
        s.bindings[a].key=key;
    }
    return out;
}

std::string describe(const Settings& s) {
    std::ostringstream out;
    out<<"mouse "<<(s.mouse?"on":"off");
    if(s.mouse)out<<" (sensitivity "<<s.sensitivity_x<<"/"<<s.sensitivity_y<<(s.invert_y?", inverted":"")
                  <<(s.capture_flight?", captured in flight":"")<<(s.mouse_buttons?"":", buttons off")<<")";
    out<<", controller "<<(s.controller?to_string(s.profile):std::string("off"));
    if(s.controller)out<<" (device "<<s.device<<", dead zone "<<s.deadzone<<", "<<s.counts_per_second<<" look counts a second"
                       <<(s.invert_pitch?", pitch inverted":"")<<")";
    return out.str();
}

} // namespace woj::controls
