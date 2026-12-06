#include "menu_animation.hpp"
#include <iostream>
using woj::mission::MenuCraftPreview;
int main() {
    int model,next,depth,yaw,flags,count;
    while(std::cin>>model>>next>>depth>>yaw>>flags>>count) {
        MenuCraftPreview state;state.model=model;state.next_model=next;
        state.depth=depth;state.yaw=std::uint16_t(yaw);state.flags=std::uint16_t(flags);
        for(int i=0;i<count;++i)state.field();
        std::cout<<state.model<<' '<<state.next_model<<' '<<state.depth<<' '<<state.yaw<<' '<<state.flags<<'\n';
    }
}
