#pragma once
#include "steering.hpp"
#include <algorithm>

namespace woj::mission {
// GAMERAPT 8010fb34 and the gyro sight feed MAING 80012bf8 a point on the
// physical nose. The final RTPS saturates camera depth and then inverts screen Y.
inline std::array<int,2> urban_sight(const steering::Vector& origin,const steering::Vector& eye,
                                     const steering::Vector& nose,const steering::Matrix& camera) {
    steering::Vector relative{},local{};
    for(int i=0;i<3;++i)relative[i]=origin[i]-eye[i]+((60000*nose[i])>>14);
    for(int r=0;r<3;++r)for(int k=0;k<3;++k)
        local[r]+=int((std::int64_t(relative[k])*camera[3*r+k])>>14);

    int depth=std::clamp(local[2],0,65535),quotient=0x1ffff;
    if(depth>125) {
        int numerator=250;
        while(depth<32768){depth*=2;numerator*=2;}
        const int index=(depth-32768+64)>>7;
        const int seed=std::clamp(((0x40000/(256+index)+1)/2),257,512);
        const int first=(0x2000080-depth*seed)>>8;
        const int reciprocal=(128+first*seed)>>8;
        quotient=int((std::int64_t(numerator)*reciprocal+32768)>>16);
    }
    auto screen=[&](int center,int axis) {
        const auto offset=std::int64_t(std::clamp(local[axis],-32768,32767))*quotient;
        return std::clamp(center+int(offset>>16),-1024,1023);
    };
    return {screen(160,0),256-screen(128,1)};
}
}
