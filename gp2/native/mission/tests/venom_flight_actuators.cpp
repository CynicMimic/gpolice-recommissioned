#include "flight.hpp"
#include <iostream>

int main(int argc, char** argv) {
    if(argc!=2)return 1;
    auto tables=woj::mission::load_steering_tables(argv[1]);
    woj::mission::FlightWorld world;
    world.math_tables=&tables;
    woj::mission::Flight flight;
    flight.spawn({}, 0);
    flight.set_vehicle(3365);
    int pad;
    while (std::cin >> pad) {
        woj::mission::FlightInput input;
        input.raw_pad = ((pad & 256) ? 1 : 0) | ((pad & 32) ? 512 : 0) |
                        ((pad & 4) ? 4096 : 0) | ((pad & 8) ? 8192 : 0) |
                        ((pad & 64) ? 1024 : 0);
        flight.step(.02, input, world);
        const auto& state = flight.venom;
        std::cout << state.throttle << ' ' << state.saved_reverse << ' ' << state.mode << ' '
                  << state.grade << ' ' << state.strafe << ' ' << state.lift << ' '
                  << state.side << ' ' << state.previous_side << ' '
                  << state.forward_release << ' ' << state.reverse_release << '\n';
    }
}
