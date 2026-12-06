#pragma once
namespace woj::mission::steering {
// MAING8007160c–800716c4; base is50 clocks in cities and100 in space.
inline int aircraft_initial_delay(bool space,int base,unsigned random) {
    return space?int(random%unsigned(base*8))+1:(int(random%4)+1)*base;
}
}
