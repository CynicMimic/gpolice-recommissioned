#pragma once
#include "game_clock.hpp"
#include <string_view>

namespace woj::mission {
struct ResultHud {
    std::string_view caption;
    int x=0;
    bool closing=false;
    int white=0, rows=0, columns=0;
};

// The clock is global to the flight. The blink does not restart when the
// outcome changes. The two overlays have different horizontal coordinates.
inline ResultHud result_hud(bool space,bool tracking,bool custom,std::uint32_t now,
                            int success,int failure) {
    if(success<0 && failure<0)return {};
    if(custom) {
        // Keep the authored Play success and retry screens unchanged.
        if(success>=0 && now%1024>=201)return {"MISSION ACCOMPLISHED",100};
        return {};
    }
    // Phase 5 at 80019248 writes 8004ed90 on the first field at +12000.
    // The city HUD uses it in 800c8f48. The orbital overlay reads 8004ed94.
    if(!space && failure>=0 && now>=unsigned(failure)+12000) {
        const auto first=pal_clock(((std::uint64_t(failure)+12000)*50+1039)/1040);
        const int elapsed=now>first+2000?int(now-first-2000):0;
        ResultHud out{};
        out.closing=true;
        if(elapsed>0) {
            out.white=elapsed<300?elapsed*255/300:255;
            out.rows=elapsed<300?elapsed*127/300:127;
            out.columns=elapsed<400?0:elapsed<700?elapsed*160/700:160;
        }
        return out;
    }
    // 80109278/80109354 in town, 800c06e8/800c07cc in space.
    if(now%1024<(tracking?513u:201u))return {};
    if(success>=0)return {"MISSION ACCOMPLISHED",space?196:100};
    return {"MISSION FAILED",space && !tracking?214:118};
}
}
