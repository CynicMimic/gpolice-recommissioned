#pragma once
// Frame-time breakdown for the GP2 frame benchmark (docs/FRAME-PARTS.md).
//
// Off unless WOJ_FRAME_PARTS is set, and then only a few clock reads a frame.
//   WOJ_FRAME_PARTS=cpu     time each part of the drawn frame on the CPU.
//                           OpenGL queues work, so a part's time is what the
//                           game and the driver spend issuing it, plus any
//                           wait the driver imposes while the GPU catches up.
//   WOJ_FRAME_PARTS=finish  also call glFinish at every part boundary, so the
//                           GPU's work lands in the part that queued it. This
//                           serialises CPU and GPU and lowers the frame rate;
//                           use it to attribute time, not to measure speed.
//   WOJ_SKIP_PARTS=a,b      leave those parts out of the picture (benchmark
//                           only: the image is incomplete). Names as below.
// The times appear as part_*_ms columns at the end of the --frame-log CSV.
#include <array>

namespace woj::mission::frame_parts {

enum class Part {
    queue,      // finish mode: waiting for the previous frame's GPU work
    setup,      // frame start to the scene: targets, viewport, clear
    sky,        // urban sky gradient or space environment
    city,       // city visibility, lighting and static geometry
    fields,     // gate and force fields
    traffic,    // civilian road traffic
    craft,      // mission actors, including the player's craft, and glows
    fragments,  // debris and wreckage, and deferred shadow effects
    shots,      // projectiles and tracers
    effects,    // particle effects and explosions
    cockpit,    // the cockpit model
    overlays,   // after the scene: resolve, fades and flashes
    hud,        // HUD, briefing and pause panels
    post,       // after the HUD: flight blur, FPS counter, pointer, captures
    count
};
constexpr std::size_t part_count=std::size_t(Part::count);
using Times=std::array<double,part_count>;   // seconds

enum class Mode { off, cpu, finish };

// Reads WOJ_FRAME_PARTS and WOJ_SKIP_PARTS once and logs the choice.
void configure();
Mode mode();
inline bool enabled() {return mode()!=Mode::off;}
const char* name(Part);
// True when WOJ_SKIP_PARTS names this part. Always false when nothing is skipped.
bool skip(Part);
// At drawing start (where the frame log's draw_ms begins).
void begin_frame();
// At the end of a part: the time since the previous mark is added to it.
void mark(Part);
// The parts of the frame drawn since begin_frame, then cleared.
Times take();

} // namespace woj::mission::frame_parts
