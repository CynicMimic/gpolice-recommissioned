#include "armament.hpp"

#include <iostream>

using namespace woj::mission;

// The verifier seeds the same inventory, mount toggle and PAL time as the original controller.
int main() {
    int model,primary,secondary,rail,steps;
    while(std::cin >> model >> primary >> secondary >> rail >> steps) {
        PlayerInventory inventory;
        inventory.configure(model);
        inventory.primary=primary;
        inventory.secondary=secondary;
        inventory.slots.fill(50);
        Armament guns;
        guns.clock=39979;
        guns.rail=rail;
        for(int field=0;field<steps;++field) {
            int mask,elapsed,target;
            if(!(std::cin >> mask >> elapsed >> target))return 2;
            guns.update(inventory,elapsed,mask&0x8000,mask&0x10,mask&0x200,target);
            std::cout << inventory.slots[primary] << ' ' << inventory.slots[secondary];
            for(const auto& request:guns.requests) {
                std::cout << ' ' << int(request.effect) << ',' << request.type << ',' << request.salvo_index
                          << ',' << int(request.muzzle) << ',' << request.side_impulse << ',' << request.up_impulse;
            }
            std::cout << '\n';
        }
    }
}
