#pragma once
#include "steering.hpp"
#include <algorithm>

namespace woj::mission {
// GP3DGR/GP3DSP cockpit draws install three directional lights. Their rows are
// in world space. Rotate them into the cockpit SHP's basis before lighting its normals.
struct CockpitLight {
    steering::Matrix rows{};
    std::array<int,3> ambient{};
    CockpitLight(const steering::Matrix& pose,std::array<int,3> background):ambient(background) {
        constexpr int source[3][3]={{-2365,2364,-2365},{2364,2364,2364},{0,4096,0}};
        for(int r=0;r<3;++r)for(int j=0;j<3;++j) {
            int dot=0;
            for(int k=0;k<3;++k)dot+=source[r][k]*pose[3*j+k];
            rows[3*r+j]=std::int16_t(dot>>14);
        }
    }
    std::array<int,3> shade(const std::array<std::int16_t,4>& n) const {
        if(!n[3])return {127,127,127};
        int power[3]{};
        for(int r=0;r<3;++r) {
            int dot=0;
            for(int k=0;k<3;++k)dot+=rows[3*r+k]*n[k];
            power[r]=std::max(0,dot>>14);
        }
        std::array<int,3> rgb{};
        for(int k=0;k<3;++k) {
            const int local=(1536*(power[0]+power[1])+(k==2?1536:1024)*power[2])>>12;
            rgb[k]=std::clamp((127*((ambient[k]<<4)+local))>>12,0,255);
        }
        return rgb;
    }
};
}
