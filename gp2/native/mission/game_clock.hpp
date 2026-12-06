#pragma once
#include <cstdint>

namespace woj::mission {
// PAL simulation advances 1040 original timer ticks per 50 host fields.
// Audio still mixes one real 20 ms buffer per field; authored durations,
// scheduler deadlines and material/effect keyframes use this source clock.
constexpr std::uint32_t pal_clock(std::uint64_t fields) {
    return std::uint32_t(fields*1040/50);
}
// Original 8005f80c visits all bodies together, skipping their birth clock.
// The portable simulation uses a shared 25 Hz phase; late appearances join
// that phase instead of starting an independent two-field oscillator.
constexpr std::uint64_t next_ground_body_field(std::uint32_t clock) {
    auto field=2*(std::uint64_t(clock)*25/1040+1);
    return pal_clock(field)>clock?field:field+2;
}
}
