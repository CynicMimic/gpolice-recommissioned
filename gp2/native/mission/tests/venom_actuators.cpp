#include "vehicle_gyro.hpp"
#include <iostream>

int main() {
    woj::mission::VenomActuators state;
    int pad, clock;
    while (std::cin >> pad >> clock) {
        state.update(pad, clock);
        std::cout << state.throttle << ' ' << state.saved_reverse << ' ' << state.mode << ' '
                  << state.grade << ' ' << state.strafe << ' ' << state.lift << ' '
                  << state.side << ' ' << state.previous_side << ' '
                  << state.forward_release << ' ' << state.reverse_release << '\n';
    }
}
