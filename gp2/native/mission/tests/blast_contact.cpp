#include "projectile_blast.hpp"
#include <iostream>
using namespace woj::mission;
int main() {
    int bomb,type,actor,age;
    while(std::cin>>bomb>>type>>actor>>age) {
        const auto p=explosive_blast(bomb,type,actor,age);
        if(!p.stages){std::cout<<"0\n";continue;}
        std::cout<<p.period;
        for(int v:p.half)std::cout<<' '<<v;
        std::cout<<" 0 0 0";
        for(int v:p.growth)std::cout<<' '<<v;
        std::cout<<' '<<(p.expanding()?p.stages:0)<<' '<<p.damage<<'\n';
    }
}
