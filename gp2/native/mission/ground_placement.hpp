#pragma once
namespace woj::mission::steering {
// MAING 800ada94..adb0c. The 32-unit box expansion is removed before
// placing the model's signed lower edge on the hit surface.
inline int placed_turret_height(int authored_y,int clearance,int distance) {
    return clearance+(distance<0?0:authored_y-distance-32);
}
}
