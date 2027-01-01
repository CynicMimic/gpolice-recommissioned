#pragma once
#include <cstdint>
namespace woj::mission {
enum class PlacementAction { hit, blast, kill, disappear };

// A scripted Kill schedules removal but leaves the current strength alone.
// A damage death stores -1. Further damage is ignored during the same window.
// MAING 8006c470, 8006c5b8 and 8006c848.
struct PlacementWindow {
    int hull;
    std::uint32_t due;

    template<class Draw>
    int apply(PlacementAction action,int amount,std::uint32_t when,Draw draw) {
        if(action==PlacementAction::disappear) {
            due=0;
            return 0;
        }
        const bool command=action==PlacementAction::kill;
        if(!command) {
            if(hull<0 || amount<=0)return 0;
            const auto remaining=std::int64_t(hull)-std::int64_t(amount)*(action==PlacementAction::blast?5:1);
            if(remaining>0) {
                hull=int(remaining);
                return 0;
            }
            hull=-1;
        }
        const int count=command?10:5;
        for(int i=0;i<count;++i)draw();
        if(!due)due=when+800;
        return count;
    }
};
}
