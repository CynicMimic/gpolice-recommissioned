#pragma once
// One 50 Hz field of player input as the session consumes it. Recorded
// replays supply PAL digital pad bits only (Session::field(pad, restart));
// live play adds the first G-Police port's mouse and stick look and its menu
// actions (controls.hpp, docs/CONTROLS.md).
namespace woj::mission {

struct PlayerInput {
    // PAL digital pad bits for held flight actions, in libretro order:
    // 0 Cross (forward thrust), 1 Square (cannon), 2 Select (view), 3 Start,
    // 4 Up (nose down), 5 Down (nose up), 6 Left, 7 Right, 8 Circle (secondary),
    // 9 Triangle (reverse), 10 L1 (hover), 11 R1 (next secondary),
    // 12 L2 (strafe left), 13 R2 (strafe right).
    unsigned pad=0;
    // Direct look, the first game's mouse and stick behaviour, in 65536-a-turn
    // angle units for this field: positive turns right and raises the nose.
    int look_yaw=0, look_pitch=0;
    bool hover_down=false; // held native flight action, independent of the PAL pad
    // Edges this field.
    bool previous_weapon=false;
    bool confirm=false;  // start the mission, dismiss a tutorial panel
    bool pause=false;    // pause, or resume from the pause panel
    bool back=false;     // resume from the pause panel
    bool restart=false;  // restart from the pause or result panel
};

} // namespace woj::mission
