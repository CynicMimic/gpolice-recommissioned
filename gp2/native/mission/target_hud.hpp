#pragma once
#include <array>
#include <algorithm>
#include <vector>

namespace woj::mission {
struct AcquisitionLine {
    int x0,y0,x1,y1,green0,green1,transparent;
};
struct LockLine {int x0,y0,x1,y1;std::array<int,3> colour;};
struct StarburstBox {int x,y,width,height,red;};
// GP3DSP 800c1498/800c1638: every stored lock has its own contraction clock.
inline StarburstBox starburst_box(int x,int y,int age,int aspect=11874) {
    age=std::clamp(age,0,280);
    const int width=512-492*age/280,height=256-(256-20*aspect/16384)*age/280;
    return {x-width/2,y-height/2,width,height,200*age/280};
}
inline StarburstBox starburst_dot(int index) {return {184+20*index,32,4,4,145};}
inline std::array<int,3> target_colour(int side) {
    constexpr std::array<std::array<int,3>,7> colours{{{50,50,255},{0,255,0},{255,0,0},
        {200,200,200},{240,240,16},{255,0,0},{255,128,0}}};
    return side>=0 && side<7?colours[side]:std::array<int,3>{255,255,255};
}
inline std::array<LockLine,4> lock_lines(int x,int y,bool space,int age,std::array<int,3> colour,
                                        int aspect=11874,int offset=0) {
    int rx=19+offset,ry=(space?(14*aspect/16384)*140/100:19)+offset;
    if(age<280) {rx+=300-300*age/280;ry+=300-300*age/280;for(auto& c:colour)c=c*age/280;}
    if(space) {
        const int x0=x-rx+2*rx/5,x1=x-rx+160*rx/100;
        const int y0=y-ry+2*ry/5,y1=y-ry+160*ry/100;
        return {{{x-rx,y0,x-rx,y1,colour},{x+rx,y0,x+rx,y1,colour},
                 {x0,y-ry,x1,y-ry,colour},{x0,y+ry,x1,y+ry,colour}}};
    }
    const int xl0=x-rx+rx/5,xl1=x-rx+80*rx/100,xr0=x+rx-rx/5,xr1=x+rx-80*rx/100;
    return {{{xl0,y-ry/5,xl1,y-80*ry/100,colour},{xl0,y+ry/5,xl1,y+80*ry/100,colour},
             {xr0,y+ry/5,xr1,y+80*ry/100,colour},{xr0,y-ry/5,xr1,y-80*ry/100,colour}}};
}
inline std::vector<LockLine> hit_lock_lines(int x,int y,bool space,int age,std::array<int,3> colour,
                                          int hit_age,int aspect=11874) {
    const auto base=lock_lines(x,y,space,age,colour,aspect);
    std::vector<LockLine> result(base.begin(),base.end());
    if(age>=280 && hit_age>=0 && hit_age<=250) {
        for(auto& c:colour)c=c*(250-hit_age)/250;
        for(int offset:{1,-1}) {
            auto extra=lock_lines(x,y,space,age,colour,aspect,space?0:offset);
            if(space) {
                extra[0].x0-=offset;extra[0].x1-=offset;
                extra[1].x0+=offset;extra[1].x1+=offset;
                extra[2].y0-=offset;extra[2].y1-=offset;
                extra[3].y0+=offset;extra[3].y1+=offset;
            }
            result.insert(result.end(),extra.begin(),extra.end());
        }
    }
    return result;
}
inline std::array<LockLine,5> scan_lines(int x,int y,int remaining) {
    const int phase=100-(remaining%501)/5;
    const int progress=phase<50?phase:100-phase;
    const int sweep_x=phase<50?x+15-15*progress/50:x-15+15*progress/50;
    const int extent=15*progress/50;
    const std::array<int,3> border{200,200,0},sweep{128,128,0};
    return {{{x-15,y,x,y-15,border},{x+15,y,x,y-15,border},
             {x-15,y,x,y+15,border},{x+15,y,x,y+15,border},
             {sweep_x,y-extent,sweep_x,y+extent,sweep}}};
}
inline std::array<LockLine,4> orbital_scan_lines(int x,int y,int radius,int depth,int aspect=11874) {
    const int rx=std::max(7,250*radius/(depth?depth:1)),ry=rx*aspect/16384;
    const std::array<int,3> colour{255,0,0};
    return {{{x-rx,y-ry,x+rx,y-ry,colour},{x+rx,y-ry,x+rx,y+ry,colour},
             {x+rx,y+ry,x-rx,y+ry,colour},{x-rx,y+ry,x-rx,y-ry,colour}}};
}
// Original pending-acquisition packets, before the PAL framebuffer crop.
inline std::array<AcquisitionLine,5> acquisition_lines(int x,int y,int target_x,int target_y,
                                                       bool space,int aspect=11874) {
    const int height=space?7*aspect/16384:7;
    return {{{target_x,target_y,x,y,128,0,1},
             {x-7,y,x,y-height,128,128,1},{x+7,y,x,y-height,128,128,1},
             {x-7,y,x,y+height,128,128,1},{x+7,y,x,y+height,128,128,1}}};
}
} // namespace woj::mission
