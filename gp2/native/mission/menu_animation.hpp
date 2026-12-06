#pragma once
#include <cstdint>

namespace woj::mission {
// FRONT 8007bbe0 initializes this state; 8005e164 advances it once per
// front-end callback. Keep the source integer angle and depth, including the
// one-callback hold at the far end before changing the model.
struct MenuCraftPreview {
    int model=0,next_model=0,depth=100000;
    std::uint16_t yaw=0,flags=4;
    void reset(int id) {model=id;next_model=0;depth=100000;yaw=0;flags=4;}
    void field() {
        if(flags&4) {if(depth!=14000)depth-=2000;}
        else if(flags&8) {
            if(depth==100000) {flags=4;model=next_model;}
            else depth+=2000;
        }
        yaw=std::uint16_t(yaw+356);
    }
    float angle() const {return float(yaw)*(360.f/65536.f);}
};
} // namespace woj::mission
