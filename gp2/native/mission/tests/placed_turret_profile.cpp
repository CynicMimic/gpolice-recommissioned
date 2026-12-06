#include "../placed_turret.hpp"
#include <iostream>
int main(){int raw,side;while(std::cin>>raw>>side){int row=woj::mission::placed_turret_row(raw);const auto&r=woj::mission::placed_turret_rows.at(row);constexpr unsigned classes[]{0x1000000,0x8000000,0x4000000,0x2000000};std::cout<<row;for(auto v:r.half)std::cout<<' '<<v;std::cout<<' '<<r.period<<' '<<r.flags<<' '<<r.hull<<' '<<classes[side]<<'\n';}}
