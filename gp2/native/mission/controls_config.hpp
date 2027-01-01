#pragma once
// Mouse, keyboard and controller settings in GPoliceWOJ.ini, with the first
// G-Police port's sections, key names, input codes and defaults
// ([Controller], [Keyboard], [Mouse], [MouseBindings], [PadMap]).
// See docs/CONTROLS.md. Parsing never fails: each problem is reported with its
// line and the affected binding keeps its default (or becomes unbound for a
// duplicate), as in the rest of the file.
#include <SDL_scancode.h>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace woj::controls {

// The sequel's actions. Flight actions use the first game's names; the
// sequel adds a separate secondary trigger (its PlayStation Circle) where the
// first game has Scan, and its own Restart and Quit for the pause and result
// panels. Hover down is a native extension to the PAL input.
enum Action : int {
    PitchDown, PitchUp, TurnLeft, TurnRight, Fire, FireSecondary,
    IncreaseThrust, DecreaseThrust, HoverUp, HoverDown, ChangeView,
    WeaponSelectUp, WeaponSelectDown, StrafeLeft, StrafeRight,
    Pause, Confirm, Back, Restart, Quit, SaveGame, LoadGame,
    // The first game's debug tools (its binding_actions.inc order and names),
    // unbound by default as in the first game (docs/DEBUG-TOOLS.md).
    FreeCamera, TimeStop, HUD, Shadows, Bloom, Slower, Faster,
    CamForward, CamBackward, CamLeft, CamRight, CamUp, CamDown, CamBoost,
    FOV10, FOV20, FOV30, FOV40, FOV50, FOV60, FOV70, FOV80, FOV90, FOV100, FOV110, FOV120,
    Record, DemoBrowser, Weapons, Levels, DemoView, DemoPause, DemoBar,
    DemoBack, DemoForward, DemoStart, DemoEnd, DemoPointer,
    QuickSave, QuickLoad, // in flight, default to the campaign keys
    action_count
};
inline constexpr int flight_action_count=StrafeRight+1;
inline constexpr int first_debug_action=FreeCamera;
bool conflicting_bindings(Action,Action);
bool flight_action(Action);
bool debug_action(Action);
bool camera_move_action(Action);   // CamForward..CamBoost: read only while the free camera flies

// [Keyboard] key name (the first game's; debug tools are in [DebugKey] under
// their binding name), [MouseBindings] / [DebugMouse] / [PadMap] key name and
// a short player-facing label.
struct ActionInfo { const char* keyboard; const char* binding; const char* label; };
const ActionInfo& info(Action);

// [Controller] Profile. Modern is the first game's default and the only one
// [PadMap] edits; the two PlayStation layouts are fixed, as in the first game.
enum class PadProfile { modern, weapons_of_justice, weapons_of_justice_analog2 };

// Input codes, shared with the first game's INI.
// Mouse: 1 left, 2 right, 3 middle, 4..8 further buttons, 9/10 wheel up/down,
// 11/12 wheel left/right, 13.. buttons 9 and above (button + 4). 0 is unbound.
inline constexpr int mouse_max=259;
// Pad: 1..21 SDL controller buttons (A=1, B=2, X=3, Y=4, Back=5, Guide=6,
// Start=7, L3=8, R3=9, LB=10, RB=11, D-pad up/down/left/right 12..15);
// 64 + 2*axis (+1 for the positive half) for each half axis: left stick
// 64..67, right stick 68..71, LT 73, RT 75. 0 is unbound.
// GP1 raw codes: 256..511 buttons, 512..1023 axis halves, 1024..2047
// hat directions (up/right/down/left per hat). Indices are zero-based here;
// player-facing labels are one-based. Missing hardware inputs read as zero.
inline constexpr int pad_axis_base=64, raw_button_base=256, raw_axis_base=512,
                     raw_hat_base=1024, pad_max=2047;
bool valid_pad_code(int);
int mouse_code(unsigned sdl_button);       // SDL button index -> mouse code

struct Binding { SDL_Scancode key=SDL_SCANCODE_UNKNOWN; int mouse=0, pad=0; };

struct Settings {
    // [Controller]
    bool controller=true;
    bool vibration=true;
    bool force_feedback=false;
    int force_strength=50;
    PadProfile profile=PadProfile::modern;
    std::string device="auto";            // every mapped pad/unmapped joystick, or a Device id
    bool invert_pitch=true;
    int deadzone=5120;                    // of SDL's 32767
    int counts_per_second=600;            // look counts a second at full deflection
    // [Mouse]
    bool mouse=true, capture_flight=true, invert_y=false, mouse_buttons=true;
    int sensitivity_x=100, sensitivity_y=100;   // percent, 1..400
    int wheel_step_ms=180;                      // 60..500
    std::array<Binding,action_count> bindings{};
    // [Debug], [FreeCamera], [HUD] Visible and [Demo], with the first game's
    // keys and defaults (docs/DEBUG-TOOLS.md).
    bool fov_numpad=true;                 // keypad 1..9, -, +, . choose FOV 10..120 when that FOV action is unbound
    bool level_selection=true;
    bool free_camera=true;
    int camera_speed=30000;               // world units a second, 1000..240000
    int camera_sensitivity=100;           // percent, 1..400
    bool camera_invert_y=false;
    bool hud_visible=true;
    bool demo_show_controls=true;
    bool operator==(const Settings&) const;
};
Settings defaults();

struct Problem { int line=0; std::string message; };
struct Parsed { Settings settings; std::vector<Problem> problems; };
// Reads the control sections of a GPoliceWOJ.ini text; other sections are ignored.
Parsed parse(std::string_view text);
bool controls_section(std::string_view section);
// A key the display parser leaves to this one in a shared section ([HUD] Visible).
bool controls_key(std::string_view section,std::string_view key);
// FOV10..FOV120 in degrees.
int fov_degrees(Action);

// KEY_W style names (the first game's), KEY_NONE for unbound.
std::optional<SDL_Scancode> key_from_token(std::string_view);
std::string key_token(SDL_Scancode);
// Player-facing labels: "W", "Left click", "Wheel up", "RT", "Right stick up".
std::string key_label(SDL_Scancode);
std::string mouse_label(int code);
std::string pad_label(int code);
std::string to_string(PadProfile);
std::string describe(const Settings&);

} // namespace woj::controls
