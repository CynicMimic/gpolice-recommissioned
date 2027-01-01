#pragma once
// Live mouse, keyboard and controller input, carried over from the first
// G-Police port (its controls.c, dinput.c and pad_mapping.inc). See
// docs/CONTROLS.md.
//
// Every device is read every field and merged, so the player can move between
// the mouse and keyboard and a controller at any moment, including mid-flight.
// Mouse and right-stick look turn and pitch the craft directly, as in the first
// game; keyboard and D-pad steering use the sequel's own flight model.
#include "controls_config.hpp"
#include "controls_math.hpp"
#include "player_input.hpp"
#include <SDL.h>
#include <array>
#include <bitset>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace woj::controls {

enum class Context { flight, menu, movie };
enum class Device { keyboard_mouse, controller };

struct FieldInput {
    woj::mission::PlayerInput player;
    bool save_game=false, load_game=false;
    bool quit=false;   // edge: leave the game (pause panel), mapped by the host per screen
    // Mouse menus on panels: the pointer in window coordinates, whether to
    // draw it (the mouse is on and was used since the controller), and a new
    // left click this field. On panels the mouse clicks items instead of its
    // [MouseBindings] menu actions.
    int pointer_x=0, pointer_y=0;
    bool pointer=false, click=false, pointer_held=false;
};

int profile_binding(const Settings&,Action);

struct FlightPulse;
class Controls {
public:
    Controls(const Settings&, SDL_Window*);
    ~Controls();
    Controls(const Controls&)=delete;
    Controls& operator=(const Controls&)=delete;
    // Every SDL event, before or after the window's own handling.
    void handle(const SDL_Event&);
    // Once per 50 Hz field. `context` decides which actions are read, whether
    // the mouse is captured and when held inputs must be released first.
    FieldInput field(Context context,bool focused);
    // Panel hints for the device used last: "Enter", "A", "Left click".
    std::string label(Action) const;
    // Debug tools (docs/DEBUG-TOOLS.md). After field(): whether an action is
    // held and whether it was newly pressed this field (debug actions are
    // read in every context).
    bool down(Action a) const {return down_[a];}
    bool pressed(Action a) const {return down_[a] && !was_down_[a];}
    // Held right now, for per-frame camera movement between fields.
    bool held_now(Action) const;
    // Mouse counts since the last call, for the free and spectator cameras.
    std::array<int,2> take_camera_mouse();
    // While the free camera flies (or a demo plays), the craft receives no
    // input and the mouse moves the camera, as in the first game.
    void set_camera_mode(bool on) {camera_mode_=on;}
    // Inputs held now act only after release (after time-stop or the free camera ends).
    void rearm() {first_=true;}
    void menu_settings(const Settings&);
    std::vector<std::pair<std::string,std::string>> devices() const;
    void arm_binding_capture();
    int binding_event(const SDL_Event&) const;
    void rumble(unsigned strength,unsigned milliseconds);
    void feedback(const FlightPulse&);
    // List navigation for the debug panels, once per field: arrows, Page
    // Up/Down, Home/End, the D-pad and LB/RB, with key repeat (the first
    // game's menu navigation). `step` is -1/+1 a row, -10/+10 a page.
    struct Navigation { int step=0, adjust=0; bool home=false, end=false, shift=false, west=false; int wheel=0,scroll=0; };
    Navigation navigation();
    Device last_device() const {return last_device_;}
    // Lines for the log: controllers opened or closed, capture changes.
    std::vector<std::string> take_notes();
    std::string connected() const;
    bool has_pad() const {return !pads_.empty();}
    // One row per field for --controls-log.
    struct Trace {
        std::uint64_t keys=0;
        int mouse_dx=0, mouse_dy=0, wheel=0;
        int stick_yaw=0, stick_pitch=0, look_yaw=0, look_pitch=0;
        unsigned pad=0;
        bool captured=false;
    };
    const Trace& trace() const {return trace_;}
    const Settings& settings() const {return settings_;}
private:
    struct Pad {
        SDL_GameController* handle=nullptr;
        SDL_Joystick* stick=nullptr;  // borrowed from handle, otherwise owned
        SDL_JoystickID id=-1;
        std::string name, device;
        std::bitset<pad_max+1> latch, blocked;
    };
    int device_value(const Pad&,int code,bool latched=true) const;
    void block_held(Pad&);
    void close_pad(Pad&);
    int raw(Action,Context) const;                 // 0..32767, before blocking
    int pad_value(int code) const;                 // 0..32767 across open controllers
    void refresh_devices();
    bool key_down(SDL_Scancode) const;
    bool mouse_down(int code) const;
    void open(int index);
    void close(SDL_JoystickID);
    void capture(bool on);
    void release_all();
    Settings settings_;
    SDL_Window* window_;
    std::vector<Pad> pads_;
    std::bitset<SDL_NUM_SCANCODES> key_latch_;
    std::bitset<mouse_max+1> mouse_held_, mouse_latch_;
    std::array<bool,action_count> blocked_{}, previous_{}, raw_previous_{};
    int pulse_up_=0, pulse_horizontal_=0;          // wheel codes this field
    int wheel_=0, wheel_x_=0;                      // 120 units per detent, accumulated
    double wheel_fraction_=0, wheel_x_fraction_=0;
    WheelStep wheel_step_, wheel_x_step_;
    int mouse_dx_=0, mouse_dy_=0;
    std::int64_t mouse_rem_x_=0, mouse_rem_y_=0, stick_rem_x_=0, stick_rem_y_=0;
    bool capture_requested_=false; // Flight still receives window motion if SDL refuses capture.
    std::optional<Uint32> last_capture_failure_;
    bool captured_=false, look_ready_=false, first_=true, stick_held_=false;
    bool focused_=true, west_held_=false;
    int pointer_x_=0, pointer_y_=0;
    bool pointer_known_=false, click_previous_=false, click_blocked_=false;
    bool camera_mode_=false;
    int camera_dx_=0, camera_dy_=0;
    std::array<bool,action_count> down_{}, was_down_{};
    std::array<std::uint32_t,8> nav_since_{};       // when each navigation input went down (0: up)
    std::array<std::uint32_t,8> nav_next_{};
    Context context_=Context::menu;
    Device last_device_=Device::keyboard_mouse;
    SDL_JoystickID last_pad_=-1;
    SDL_JoystickID force_pad_=-1;
    void close_force();
    void stop_force();
    bool mouse_navigation_=false;
    std::vector<std::string> notes_;
    Trace trace_;
};

} // namespace woj::controls
