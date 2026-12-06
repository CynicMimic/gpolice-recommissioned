#pragma once
#include "steering.hpp"
namespace woj::mission {
// Original MAING row rotations80021bb4/80022074/80021ee4. Angles are
// signed16-bit turns and trigonometry uses the shipped quantized sine table.
inline steering::Matrix effect_rotate(const SteeringTables& t,steering::Matrix m,int axis,int angle) {
    const int first=axis==0?1:0,second=axis==2?1:2;
    const int c=t.cosine(angle),s=(axis==1?-1:1)*t.sine(angle);
    for(int k=0;k<3;++k) {
        const int a=m[first*3+k],b=m[second*3+k];
        m[first*3+k]=std::int16_t((a*c+b*s)>>14);
        m[second*3+k]=std::int16_t((b*c-a*s)>>14);
    }
    return m;
}
}
