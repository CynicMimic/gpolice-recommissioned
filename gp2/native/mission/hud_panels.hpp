#pragma once

#include "vehicle.hpp"

namespace woj::mission {
// Static FT4 cockpit panel corners observed in six PAL snapshots per family.
// Coordinates are the original 320x256 pixels and texels, in GPU strip order.
struct HudCorner { short x,y,u,v; };
struct HudPanel { PlayerVehicle vehicle; int material; HudCorner corners[4]; };
inline constexpr HudPanel craft_panels[] = {
    {PlayerVehicle::havoc,3046,{{320,86,0,31},{320,149,63,31},{289,86,0,0},{289,149,63,0}}},
    {PlayerVehicle::havoc,3048,{{320,134,0,31},{320,197,63,31},{289,134,0,0},{289,197,63,0}}},
    {PlayerVehicle::havoc,3046,{{31,86,0,0},{31,149,63,0},{0,86,0,31},{0,149,63,31}}},
    {PlayerVehicle::havoc,3048,{{31,134,0,0},{31,197,63,0},{0,134,0,31},{0,197,63,31}}},
    {PlayerVehicle::raptor,3500,{{-1,90,63,0},{62,90,0,0},{-1,153,63,63},{62,153,0,63}}},
    {PlayerVehicle::raptor,3500,{{258,90,0,0},{321,90,63,0},{258,153,0,63},{321,153,63,63}}},
    {PlayerVehicle::raptor,3501,{{-1,147,63,0},{62,147,0,0},{-1,210,63,63},{62,210,0,63}}},
    {PlayerVehicle::raptor,3501,{{258,147,0,0},{321,147,63,0},{258,210,0,63},{321,210,63,63}}},
    {PlayerVehicle::rhino,3694,{{34,28,63,63},{97,28,0,63},{34,91,63,0},{97,91,0,0}}},
    {PlayerVehicle::rhino,3694,{{225,28,0,63},{288,28,63,63},{225,91,0,0},{288,91,63,0}}},
    {PlayerVehicle::rhino,3695,{{34,59,63,0},{34,122,0,0},{3,59,63,31},{3,122,0,31}}},
    {PlayerVehicle::rhino,3695,{{319,59,63,31},{319,122,0,31},{288,59,63,0},{288,122,0,0}}},
    {PlayerVehicle::rhino,3696,{{315,128,63,31},{315,191,0,31},{284,128,63,0},{284,191,0,0}}},
    {PlayerVehicle::rhino,3697,{{221,128,0,63},{284,128,63,63},{221,191,0,0},{284,191,63,0}}},
    {PlayerVehicle::corsair,3854,{{31,47,63,0},{94,47,0,0},{31,110,63,63},{94,110,0,63}}},
    {PlayerVehicle::corsair,3855,{{-7,85,63,0},{56,85,0,0},{-7,148,63,63},{56,148,0,63}}},
    {PlayerVehicle::corsair,3857,{{16,148,63,0},{79,148,0,0},{16,211,63,63},{79,211,0,63}}},
    {PlayerVehicle::corsair,3858,{{193,11,63,0},{256,11,0,0},{193,42,63,31},{256,42,0,31}}},
    {PlayerVehicle::corsair,3858,{{255,11,0,0},{318,11,63,0},{255,42,0,31},{318,42,63,31}}},
    {PlayerVehicle::corsair,3859,{{131,11,63,0},{194,11,0,0},{131,42,63,31},{194,42,0,31}}},
    {PlayerVehicle::corsair,3859,{{318,11,0,0},{381,11,63,0},{318,42,0,31},{381,42,63,31}}},
};
} // namespace woj::mission
