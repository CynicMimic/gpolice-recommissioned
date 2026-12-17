#pragma once
#include "display.hpp"
#include "../../../shared/settings_layout.h"

namespace woj::mission {

class GraphicsMenu {
public:
    enum Row { preset, window_mode, resolution, blur, blur_intensity, fov, vsync, aa, filtering, gamma, depth,
               bloom, intensity, shadows, opacity, haze, effects, traffic, hud, menus,
               detail, unlocked, fps, cancel, ok };
    static constexpr int visible_rows=GP_LIST_VISIBLE;
    struct Support {
        bool post=true, shadows=true, haze=true, msaa2=true, msaa4=true;
        float anisotropy=4;
    };
    Support support;
    display::Settings initial, candidate;
    void begin(const display::Settings&,display::ModeList);
    static const char* label(Row);
    std::string value(Row) const;
    int index(Row) const;
    int minimum(Row) const;
    int maximum(Row) const;
    bool enabled(Row) const;
    bool available(Row,int choice) const;
    bool can_step(Row,int) const;
    void step(Row,int);
    void select(Row,int);
    static bool slider(Row);
    std::vector<display::Change> changes() const;
private:
    int next(Row,int direction) const;
    std::vector<display::Mode> modes_;
};

}
