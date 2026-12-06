#include "cockpit_lighting.hpp"
#include <iostream>
using namespace woj::mission;
int main() {
    steering::Matrix pose{};
    std::array<int,3> ambient{};
    std::array<std::int16_t,4> normal{};
    while(std::cin>>pose[0]) {
        for(int i=1;i<9;++i)std::cin>>pose[i];
        for(int& value:ambient)std::cin>>value;
        for(auto& value:normal)std::cin>>value;
        const auto rgb=CockpitLight(pose,ambient).shade(normal);
        std::cout<<rgb[0]<<' '<<rgb[1]<<' '<<rgb[2]<<'\n';
    }
}
