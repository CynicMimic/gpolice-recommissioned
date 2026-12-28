#include "orbital_hud.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;

int main(int argc,char** argv) try {
    if(argc!=2)throw std::runtime_error("Expected steering.bin");
    const auto tables=load_steering_tables(argv[1]);
    int errors=0;
    for(int i=0;i<2048;++i) {
        int x,y,view,n,depth;
        bool visible;
        steering::Matrix basis{};
        steering::Vector delta{};
        std::cin>>x>>y>>view>>visible>>depth;
        for(auto& v:basis)std::cin>>v;
        for(auto& v:delta)std::cin>>v;
        if(!(std::cin>>n) || (n!=0 && n!=3 && n!=12))throw std::runtime_error("Invalid case");
        const auto cue=orbital_bearing(tables,basis,delta,x,y,view,visible,depth);
        bool pass=n==cue.count;
        for(int j=0;j<n;++j) {
            int a,b,c,d;
            if(!(std::cin>>a>>b>>c>>d))throw std::runtime_error("Short line");
            const auto& l=cue.lines[j];
            if(l.x0!=a || l.y0!=b || l.x1!=c || l.y1!=d) {
                if(!j && errors<6)std::cerr<<i<<" expected "<<a<<" "<<b<<" "<<c<<" "<<d
                    <<" got "<<l.x0<<" "<<l.y0<<" "<<l.x1<<" "<<l.y1<<"\n";
                pass=false;
            }
        }
        errors+=!pass;
    }
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Extra case");
    std::cout<<errors<<" differences in 2048 Corsair waypoint cases\n";
    return errors?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
