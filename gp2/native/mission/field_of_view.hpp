#pragma once
// [Camera] FOVDegrees: horizontal field of view across the centred 4:3 frame,
// with the first G-Police port's meaning and range (70..90, Hor+: wider
// screens add to the sides at the same vertical view). 0 keeps the PAL
// projection: urban distance 250 over a 160-column half-width (65.2 degrees)
// and orbital H=425 over a 256-column half-width (62.1 degrees).
// The returned scale multiplies the tangent of the view in both axes; 1 is the
// original. See docs/DISPLAY.md and docs/COCKPIT.md.
#include <cmath>
namespace woj::mission {
inline constexpr double urban_half_tangent=160.0/250, orbital_half_tangent=256.0/425;
inline constexpr int min_fov_degrees=70, max_fov_degrees=90;
inline double original_fov_degrees(bool space) {
    return 2*std::atan(space?orbital_half_tangent:urban_half_tangent)*180/3.14159265358979323846;
}
inline double fov_scale(int degrees,bool space) {
    if(degrees<=0)return 1;
    const double tangent=std::tan(degrees*3.14159265358979323846/360);
    return tangent/(space?orbital_half_tangent:urban_half_tangent);
}
}
