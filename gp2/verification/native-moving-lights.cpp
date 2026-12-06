#include "effects.hpp"
#include "city_lamps.hpp"
#include "projectile_visual.hpp"
#include <iostream>
#include <string>

int main(int argc,char** argv) {
    using namespace woj::mission;
    if(argc!=2)return 2;
    int rows=0;
    if(std::string(argv[1])=="beacons") {
        unsigned descriptor;
        int age,previous,expected;
        while(std::cin>>descriptor>>age>>previous>>expected) {
            const auto glow=craft_glow(descriptor,0);
            if(glow.beacon_scale(age,previous)!=expected)return 1;
            ++rows;
        }
        if(rows!=3002)return 1;
    } else if(std::string(argv[1])=="lamps") {
        CityLampClock lamps;
        unsigned clock,random;
        while(std::cin>>clock>>random) {
            lamps.advance(clock);
            if(lamps.random!=random)return 1;
            for(auto value:lamps.gain) {
                int expected;
                if(!(std::cin>>expected) || expected!=value)return 1;
            }
            ++rows;
        }
        if(rows!=1000)return 1;
    } else if(std::string(argv[1])=="pavement") {
        int ambient,sun,direction,local,expected;
        while(std::cin>>ambient>>sun>>direction>>local>>expected) {
            if(urban_shade(ambient,sun,direction,0,local)!=expected)return 1;
            ++rows;
        }
        if(rows!=1269)return 1;
    } else if(std::string(argv[1])=="missiles") {
        int kind,phase,radius;
        std::array<int,3> rgb{};
        while(std::cin>>kind>>phase>>radius>>rgb[0]>>rgb[1]>>rgb[2]) {
            const auto light=urban_missile_light(kind,phase);
            if(light.radius!=radius || light.colour!=rgb)return 1;
            ++rows;
        }
        if(rows!=34)return 1;
    } else return 2;
    std::cout<<rows<<" original "<<argv[1]<<" states matched\n";
}
