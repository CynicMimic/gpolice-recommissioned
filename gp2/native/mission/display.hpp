#pragma once
// SDL window creation for the configured display. See docs/DISPLAY.md.
#include "display_config.hpp"
#include <SDL.h>
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

namespace woj::display {

struct Mode {
    int w=0, h=0;
    bool operator==(const Mode& o) const {return w==o.w && h==o.h;}
};
struct ModeList {
    int monitor=0;
    std::string name;
    Mode desktop;
    std::vector<Mode> modes;   // 640x480..8192x8192, one entry per size, by area then width
    bool offers(int w,int h) const;
};
// Requires SDL video. Out-of-range monitors fall back to 0.
ModeList modes_for(int monitor);
void print_modes(std::ostream&, const Settings&);

// The effective window state the game opened or switched to.
struct WindowState {
    int monitor=0;
    bool fullscreen=false;
    int picture_w=0, picture_h=0;
    int window_w=0, window_h=0, drawable_w=0, drawable_h=0, mode_w=0, mode_h=0, refresh=0;
    std::string text() const;
};

class Window {
    // The SDL window keeps a pointer to the requested size across Window moves.
    struct Output;
    std::unique_ptr<Output> output_;
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window_{nullptr,SDL_DestroyWindow};
    Settings settings_;
    std::vector<std::string> notes_;
    bool fullscreen_=false;
    int windowed_w_=0, windowed_h_=0;
    struct Preview {
        Settings settings;
        WindowState state;
        int x,y,windowed_w,windowed_h;
        bool maximized;
    };
    std::optional<Preview> preview_;
    bool enter_fullscreen();
    void enter_windowed();
    void update_picture();
public:
    // Creates an OpenGL window, validating the request against the monitor.
    // An unavailable fixed fullscreen mode falls back to Desktop; a failed
    // Desktop fullscreen falls back to a window. Notes record each decision.
    Window(const char* title, const Settings&);
    ~Window();
    Window(Window&&) noexcept;
    Window& operator=(Window&&) noexcept;
    void swap();
    SDL_Window* get() const {return window_.get();}
    WindowState state() const;
    const std::vector<std::string>& notes() const {return notes_;}
    // F11: switch between fullscreen and windowed for this session only.
    void toggle_fullscreen();
    void preview_resolution(const Settings&);
    void finish_preview(bool keep);
    // Returns true when the event was a display key handled here.
    bool handle(const SDL_Event&);
};

} // namespace woj::display
