#pragma once
#include "program.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string_view>

namespace woj::mission {
// On the disc 800cdd4c selects the target by level and 800c5b04 supplies
// the orbital value. The same limits are encoded by the deadlines armed
// alongside Special(2). A custom script may omit that timer or arm several.
inline std::uint32_t lap_target_clock(const std::vector<Event>& events) {
    std::uint32_t target=0;
    for(const auto& event:events) {
        const bool starts=std::any_of(event.actions.begin(),event.actions.end(),[](const Instruction& a) {
            return a.code==20 && !a.args.empty() && a.args[0]==2;
        });
        if(!starts)continue;
        for(const auto& action:event.actions) {
            if(action.code!=0 || action.args.empty() || action.args[0]<0 ||
               std::size_t(action.args[0])>=events.size())continue;
            const auto& timer=events[action.args[0]];
            if((timer.test!=1 && timer.test!=38) || timer.args.empty() || timer.args[0]<=0)continue;
            const auto duration=std::uint64_t(timer.args[0])*(timer.test==38?1:1000);
            if(duration>std::numeric_limits<std::uint32_t>::max() || (target && target!=duration))return 0;
            target=std::uint32_t(duration);
        }
    }
    return target;
}

// PAL 800cddb8 (city), 800c5a30 (space), 800155b0 (format). Positions
// are local to each instrument projection. The best label remains visible
// while the empty time flashes. Hundredths are truncated, never rounded.
template<class Draw>
void lap_display(bool space,int mode,std::uint32_t now,std::uint64_t start,
                 std::uint64_t best,std::uint64_t last,std::uint32_t target,Draw draw) {
    if(!mode)return;
    auto row=[&](int x,int y,int red,int green,int blue,std::string_view title,std::uint64_t time,bool blink=false) {
        char formatted[24];
        std::string_view value="--.--.--";
        if(time) {
            std::snprintf(formatted,sizeof formatted,"%02llu:%02u:%02u",
                          static_cast<unsigned long long>(time/60000),unsigned(time/1000%60),unsigned(time/10%100));
            value=formatted;
        } else if(blink && now%512<=100)value={};
        draw(x,y,red,green,blue,title,value);
    };
    row(18,24,space?255:210,0,0,"BEST LAP:",best,!space);
    row(18,38,0,0,255,"LAST LAP:",last);
    row(space?83:18,space?24:52,0,255,0,"THIS LAP:",mode==2 && now>=start?now-start:0);
    row(space?83:18,space?38:66,255,255,255,"TARGET LAP:",target);
}
}
