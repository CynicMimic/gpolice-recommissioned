#pragma once
#include <array>
#include <cstdint>

namespace woj::mission {
// MAING 8009c87c/8009c90c and 800ab628. Both colours share the transition
// clock; a command captures only its own current colour as the new origin.
struct ScriptLighting {
    using Colour = std::array<int,3>;
    Colour ambient{80,80,80}, sun{200,200,200};
    Colour ambient_from=ambient, sun_from=sun;
    std::uint32_t start=0, end=0;
    bool enabled=false;
    static Colour interpolate(Colour from,Colour target,std::uint32_t begin,
                              std::uint32_t finish,std::uint32_t now) {
        if(now>finish || finish==begin) return target;
        for(unsigned k=0;k<3;++k)
            target[k]=std::uint8_t(from[k]+std::int64_t(target[k]-from[k])*
                std::int32_t(now-begin)/std::int32_t(finish-begin));
        return target;
    }
    Colour ambient_at(std::uint32_t now) const {return interpolate(ambient_from,ambient,start,end,now);}
    Colour sun_at(std::uint32_t now) const {return interpolate(sun_from,sun,start,end,now);}
    void command(bool sunlight,Colour target,int seconds,std::uint32_t now) {
        for(auto& value:target)value=std::uint8_t(value);
        if(sunlight){sun_from=sun_at(now);sun=target;}
        else {ambient_from=ambient_at(now);ambient=target;}
        start=now;end=now+std::uint32_t(seconds)*1000u;enabled=true;
    }
};
}
