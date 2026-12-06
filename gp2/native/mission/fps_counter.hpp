#pragma once
// [Overlay] ShowFPS: the first game's gameplay FPS counter, as its port draws
// it (native-recomp docs/NATIVE-FPS.md, src/render/fps_overlay.c, 7 November
// 2026). See docs/FRAME-RATE.md.
//
// - Counts frames actually presented (after each buffer swap) against a
//   monotonic millisecond clock, never draw attempts.
// - Shows "FPS --" while collecting, then "FPS 143.9" with one decimal place,
//   refreshed after at least 500 ms.
// - Starts a fresh sample after a gap of more than 1500 ms, a clock that runs
//   backwards, or any frame that does not count (outside flight).
// - White angular vector glyphs in fixed 24-pixel cells, 8 pixels in from the
//   top-right corner of the game picture, measured in drawable pixels, so the
//   counter is the same size at every resolution.
//
// No display or OpenGL is needed here; Renderer::fps_counter draws the lines.
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace woj::mission {

class FpsCounter {
public:
    // Call once after every presented frame. `counting` is true only for
    // frames that show flight; anything else (briefing, tutorial panel, pause,
    // result screen, movie) clears the sample, as the first game does for its
    // menus, pause screen and movies.
    void presented(bool counting,std::uint64_t now_ms);
    void reset();
    const std::string& label() const {return label_;}
    bool ready() const {return ready_;}
    std::uint64_t tenths() const {return tenths_;}   // frames a second x10
    std::uint64_t updates() const {return updates_;}
    static constexpr std::uint64_t refresh_ms=500, gap_ms=1500;
private:
    bool tracking_=false,ready_=false;
    std::uint64_t epoch_ms_=0,previous_ms_=0,frames_=0,tenths_=0,updates_=0;
    std::string label_="FPS --";
};

// Placement in drawable pixels with the origin at the top left.
struct FpsLayout { int x=0,y=0,width=0,height=0,scale=4; };
// The first game's layout: cells 6*scale pixels wide and high, an 8-pixel
// margin from the top and right of the viewport (vx,vy,vw,vh, top-left
// origin). Empty when the viewport is outside 320x200..8192x8192 or the text
// does not fit.
std::optional<FpsLayout> fps_layout(int vx,int vy,int vw,int vh,std::size_t characters,int scale=4);
// One-pixel line segments (x0,y0,x1,y1, drawable pixels, top-left origin)
// for the label: each glyph stroke repeated side by side for the first game's
// stroke thickness, ((scale+2)/3) pixels at 100 % weight. Characters outside
// '*'..'Z', such as the space, leave their cell empty.
std::vector<std::array<int,4>> fps_lines(const FpsLayout&,std::string_view label);
// The pixels those strokes light, both ends included (Bresenham), so the
// counter is the same pixels wherever it is drawn and on every GL driver.
std::vector<std::array<int,2>> fps_pixels(const FpsLayout&,std::string_view label);

} // namespace woj::mission
