#include "urban_sight.hpp"
#include <iostream>
using namespace woj::mission;
int main() {
    steering::Vector origin{},eye{},nose{};
    steering::Matrix camera{};
    while(std::cin>>origin[0]) {
        std::cin>>origin[1]>>origin[2];
        for(int& v:eye)std::cin>>v;
        for(int& v:nose)std::cin>>v;
        for(auto& v:camera)std::cin>>v;
        const auto xy=urban_sight(origin,eye,nose,camera);
        std::cout<<xy[0]<<' '<<xy[1]<<'\n';
    }
}
