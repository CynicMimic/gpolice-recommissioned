#include "projectile_visual.hpp"
#include <iostream>
using namespace woj::mission;
int main() {
    int type,salvo,slot,updates,angle,tint,count=0;
    while(std::cin>>type>>salvo>>slot>>updates>>angle>>tint) {
        const auto state=missile_exhaust(type,salvo,slot,updates);
        if(state.rotation!=angle || state.tint!=unsigned(tint)) {
            std::cerr<<type<<" salvo "<<salvo<<" slot "<<slot<<" updates "<<updates
                     <<" expected "<<angle<<" "<<tint<<" got "<<state.rotation<<" "<<state.tint<<"\n";
            return 1;
        }
        ++count;
    }
    std::cout<<count<<" original exhaust states matched\n";
    return count==0;
}
