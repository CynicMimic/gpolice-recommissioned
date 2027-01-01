#pragma once

// Shared hull with three independent pilot deadlines. The struck
// pilot runs 8007781c. The other two retain their individual deadlines.
namespace woj::mission {
struct ShipDescent {
    int owner=-1; // Section index of the pilot taking lethal damage.
    int state=0, timer=0;
    int vertical_change=0;
    bool registered[3]={true,true,true};

    // A section enters its breakup pass on the callback after state 31.
    // Other pilots deliver the loss on their next turns (800765f8).
    template<class Random>
    void step(int index,int when,int visible_count,Random random) {
        if(index==owner) {
            if(state==0)state=30;
            else if(state==30) {
                if(timer==0)timer=when;
                vertical_change-=4;
                for(int i=0;i<12;++i)random();
                if(when-timer>3000)state=31;
            } else if(state==31) {
                state=21;
                for(int i=0;i<30+50*visible_count;++i)random();
            }
        }
        if(state==21)registered[index]=false;
    }
};
}
