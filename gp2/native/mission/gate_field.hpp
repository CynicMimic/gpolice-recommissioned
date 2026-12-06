#pragma once
#include "collision.hpp"
#include <algorithm>
#include <cstdlib>

namespace woj::mission {

// GP3DGR 800f227c and 800f2a7c use the same subdivision in the two wall planes.
// Coordinates are the horizontal tangent of the wall and world altitude.
template<class Draw>
void field_cell(int tangent,int height,int ceiling,int lower,int upper,
                const CollisionGate* opening,int axis,Draw draw) {
    if(!opening && (height>ceiling || tangent<=lower || tangent>=upper))return;
    for(int x:{tangent-32768,tangent+32768})for(int y:{height-32768,height+32768}) {
        if(!opening || std::abs(x-opening->position[axis])>=0xeccf ||
           std::abs(y-(opening->raw_height()+0x2ce7))>=0xd4e7) {
            if(y<ceiling)draw(2267,x,y);
            continue;
        }
        const int gate_x=opening->position[axis];
        const int gate_y=opening->raw_height();
        for(int sx:{x-16384,x+16384})for(int sy:{y-16384,y+16384}) {
            if(std::abs(sx-gate_x)>=0x6ccf+16384 || std::abs(sy-(gate_y+0x2ce7))>=0x94e7) {
                if(sy<ceiling)draw(2268,sx,sy);
            } else if((sx>>10)==(gate_x>>10)) {
                const int top=gate_y+0x81ce;
                if(top>sy-16384 && top<sy+16384)
                    for(int row=sy+15360;row-1024>=top;row-=2048)draw(2269,sx,row);
            } else if(std::abs(sx-gate_x)>1024) {
                draw(2270,sx+(sx<gate_x?-8192:8192),sy);
            }
        }
    }
}

}
