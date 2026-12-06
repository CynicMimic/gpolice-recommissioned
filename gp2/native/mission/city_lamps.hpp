#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace woj::mission {

// GP3DGR 800ed890/800ed8f0. The city has its own random stream. Advance it on
// simulation frames so SDL redraws of the same field preserve every lamp.
struct CityLampClock {
    std::array<int,23> gain{};
    std::array<unsigned,23> last{};
    std::array<bool,23> rising{};
    unsigned random=0;
    CityLampClock(){gain.fill(16384);}
    unsigned draw(){random=random*12345u+1u;return random&65535u;}
    int intensity(unsigned channel,unsigned strength) const {
        const int factor=channel<gain.size()?gain[channel]:16384;
        return (int(strength)*factor+8192)>>14;
    }
    void advance(unsigned clock) {
        constexpr unsigned periods[]={5,10,50};
        constexpr int speeds[]={12800,5120,1280};
        for(int i=1;i<=6;++i) {
            const auto period=periods[(i-1)%3];
            const int low=i<=3?8192:0;
            if(clock<=last[i]+period)continue;
            const unsigned elapsed=clock-last[i]-period;
            const int delta=int(speeds[(i-1)%3]*elapsed>>8);
            gain[i]=std::clamp(gain[i]+(rising[i]?delta:-delta),low,16384);
            if(gain[i]==low)rising[i]=true;
            if(gain[i]==16384)rising[i]=false;
            last[i]=clock-elapsed%period;
        }
        constexpr unsigned flicker_periods[]={30,100,200};
        for(int i=7;i<=12;++i) {
            const unsigned value=draw();
            if(clock-last[i]<=flicker_periods[(i-7)%3])continue;
            if(rising[i] && value>55000){rising[i]=false;gain[i]=i<=9?8192:0;}
            else if(!rising[i] && value<55000){rising[i]=true;gain[i]=16384;}
            last[i]=clock;
        }
        constexpr unsigned noise_periods[]={40,100,300};
        for(int i=13;i<=21;++i) {
            if(clock-last[i]<=noise_periods[(i-13)/3])continue;
            const unsigned value=draw();
            switch((i-13)%3) {
            case 0:gain[i]=12288+(value>>4);break;
            case 1:gain[i]=8192+(value>>3);break;
            default:gain[i]=4096+(value>>3)+(value>>4);break;
            }
            last[i]=clock;
        }
        while(clock-last[22]>=60) {
            gain[22]+=rising[22]?600:-600;
            if(gain[22]==8584)rising[22]=true;
            if(gain[22]==16384)rising[22]=false;
            last[22]+=60;
        }
    }
};

struct CityLamp {
    std::uint8_t strength=0,channel=0;
    std::uint16_t colour=0;
    std::array<std::int16_t,3> normal{};
};
}
