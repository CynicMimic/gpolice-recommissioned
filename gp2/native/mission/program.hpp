#pragma once
#include <cstdint>
#include <vector>

namespace woj::mission {
using MissionBytes = std::vector<std::uint8_t>;

struct Instruction {
    unsigned code;
    std::vector<int> args;
};
struct Event {
    unsigned test;
    std::vector<int> args;
    std::vector<Instruction> actions;
    bool armed = false;
    double due = 0;
    bool fired = false;
    bool executing = false; // PAL status -2 during nested action lists.
    std::uint64_t timer_order = 0;
};
struct Program {
    int player = -1;
    std::vector<int> objects, messages;
    std::vector<Event> events;
};

// Resolve on-disc offsets to original list indices before executing any event.
Program decode_program(const MissionBytes& script);
int mission_word(const MissionBytes&, int offset);
int mission_half(const MissionBytes&, int offset);
}
