#pragma once
#include <array>

namespace woj::mission {
struct BlastProfile {
    int period=250,stages=3;
    std::array<int,3> half{2048,2048,2048},growth{100,100,100};
    int damage=600;
    bool expanding()const{return growth[0] || growth[1] || growth[2];}
};

// MAING 8006a5f8/8006ad24 (bombs),80096b1c/80097380 (missiles),
// when their original presentation branch is eligible. Empty profiles emit no
// collision volume. Static volumes retire at their first actor contact.
inline BlastProfile explosive_blast(bool bomb,int type,bool actor,int age) {
    BlastProfile p{1000,1,{4096,4096,4096},{0,0,0},600};
    if(bomb) {
        if(type==2 || type==8)return {100,32,{4096,4096,4096},{2000,500,2000},5000};
        if(type==3 || type==5) {
            p.damage=200;
            if(actor)p.half={2048,2048,2048};
        } else if(type==10 && actor)p.damage=25000;
        else if(type<1 || type>12 || type==4 || type==7)p.stages=0;
    } else {
        if(type==12 || type==15)p.damage=actor?600:200;
        else if(type==17) {
            if(age<200)p.stages=0;
            else return {20,5,{10000,10000,10000},{10,10,10},1000};
        } else if(type!=18)p.stages=0;
    }
    return p;
}
}
