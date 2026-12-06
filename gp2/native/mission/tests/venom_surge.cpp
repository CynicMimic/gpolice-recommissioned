#include "vehicle_gyro.hpp"
#include <iostream>
int main() {
    woj::mission::VenomActuators s;
    int velocity, pitch;
    while (std::cin >> s.throttle >> s.mode >> s.grade >> velocity >> pitch)
        std::cout << s.surge_velocity(velocity, pitch) << '\n';
}
