#include "gate_field.hpp"
#include <array>
#include <iostream>
#include <vector>

int main() {
    using namespace woj::mission;
    int tangent,height,ceiling,lower,upper,z,y,opened,count,rows=0;
    while(std::cin>>tangent>>height>>ceiling>>lower>>upper>>z>>y>>opened>>count) {
        CollisionGate gate{};
        gate.position={0,y,z};gate.open=opened;
        const bool overlaps=opened && std::abs(tangent-z)<0x16ccf &&
                            std::abs(height-(gate.raw_height()+0x2ce7))<0x154e7;
        std::vector<std::array<int,3>> draws;
        field_cell(tangent,height,ceiling,lower,upper,overlaps?&gate:nullptr,2,
                   [&](int model,int x,int altitude){draws.push_back({model,x,altitude});});
        std::sort(draws.begin(),draws.end());
        std::vector<std::array<int,3>> expected(count);
        for(auto& entry:expected)for(auto& v:entry)if(!(std::cin>>v))return 1;
        if(draws!=expected) {
            std::cerr<<"Gate cell "<<rows<<" at "<<tangent<<","<<height<<" differs\n";return 1;
        }
        ++rows;
    }
    std::cout<<rows<<" PAL field cell submissions matched\n";
    return rows!=1188;
}
