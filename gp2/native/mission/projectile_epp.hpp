#pragma once
#include "steering.hpp"

namespace woj::mission {
// MAING 80080438. The contact normal is the original Q14 collision-plane
// normal, not a direction to normalize again. Matrix products round each term.
inline steering::Vector epp_surface_velocity(const SteeringTables& t,steering::Vector velocity,
                                             steering::Vector normal,bool first_contact) {
    using steering::Matrix;
    const int h=std::int16_t(t.root(unsigned(normal[0]*normal[0]+normal[2]*normal[2])));
    Matrix m{};
    if(h) {
        const int x=std::int16_t(normal[0]*16384/h),z=std::int16_t(normal[2]*16384/h);
        m={std::int16_t(z),0,std::int16_t(-x),std::int16_t((-normal[1]*x)>>14),std::int16_t(h),
           std::int16_t((-normal[1]*z)>>14),std::int16_t(normal[0]),std::int16_t(normal[1]),std::int16_t(normal[2])};
    } else {
        const auto vertical=std::int16_t(normal[1]>0?16384:-16384);
        m={16384,0,0,0,0,std::int16_t(-vertical),0,vertical,0};
    }
    steering::Vector local{},out{};
    for(int i=0;i<2;++i) {
        for(int j=0;j<3;++j)local[i]+=int((std::int64_t(velocity[j])*m[i*3+j])>>14);
        if(first_contact)local[i]/=4;
    }
    for(int i=0;i<3;++i) {
        for(int j=0;j<2;++j)out[i]+=int((std::int64_t(local[j])*m[j*3+i])>>14);
        out[i]+=(100*m[6+i])>>14;
    }
    return out;
}

// MAING 8007fb90: wall-contact EPPs cycle through seven stages, shedding a
// three-stage damage volume at stage16. Free-flight types keep a50-clock timer.
inline bool epp_maintenance(int& type,steering::Vector& velocity) {
    bool pulse=false;
    if(type>=10) {
        if(type==16){type=10;pulse=true;}
        else type=(type+1)&255;
        if(type>=10)velocity[1]-=1000;
    }
    return pulse;
}
}
