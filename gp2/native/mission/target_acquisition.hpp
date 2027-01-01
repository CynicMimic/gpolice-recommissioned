#pragma once
#include <algorithm>
#include <cstdlib>
#include <vector>

namespace woj::mission {
struct TargetProjection {
    int id=-1,x=0,y=0,depth=0;
    bool visible=false,excluded=false;
    int classification=1,hud_depth=800000;
};
struct TargetAcquisition {
    int current=-1,pending=-1,x=160,y=128;
    int lock_age=280;
    bool initialized=false;
    bool following=false; // GAMERAPP 8011f984
    // MAING 800acf6c. Input order is the original target-list traversal order.
    void select(const std::vector<TargetProjection>& targets,bool space,bool starburst,
                int aim_x,int aim_y) {
        const int center=space?256:160;
        if(!initialized){x=center;y=128;initialized=true;}
        int score=space?286:204;
        const TargetProjection* best=nullptr;
        bool current_present=false;
        for(const auto& t:targets) {
            if(t.id==current)current_present=true;
            // The original early depth rejection precedes current-target invalidation.
            if(space && t.depth>(starburst?600000:300000))continue;
            const bool eligible=t.visible && !t.excluded &&
                std::abs(t.x-aim_x)<(space?(starburst?15:200):100) &&
                std::abs(t.y-aim_y)<(starburst?30:80);
            if(!eligible){if(t.id==current)current=-1;continue;}
            const int dx=std::abs(t.x-center),dy=std::abs(t.y-128);
            const int rank=std::max(dx,dy)+std::min(dx,dy)/2;
            if(rank<score || (rank==score && (!best || t.depth<=best->depth))) {
                best=&t;score=rank;
            }
        }
        if(!current_present)current=-1;
        const int candidate=best?best->id:-1;
        if(candidate==current) {
            pending=-1;x=best?best->x:center;y=best?best->y:128;
        } else if(space && starburst)current=candidate;
        else {
            pending=candidate;
            if(!best){current=-1;x=center;y=128;}
            else if(std::abs(x-best->x)<2 && std::abs(y-best->y)<2) {
                current=candidate;pending=-1;x=best->x;y=best->y;lock_age=0;
            }
        }
    }
    // GAMERAPP 801218f0..801219c4. A held primary follows an acquired
    // target. A pending reticle alone does not engage the controller.
    void raptor_lock(const std::vector<TargetProjection>& targets,int aim_x,int aim_y,
                     bool primary,int now,int& last) {
        if(!following && now-last>300) {
            select(targets,false,false,aim_x,aim_y);
            if(current>=0)last=now;
        }
        if(current>=0 && std::none_of(targets.begin(),targets.end(),
            [&](const auto& t){return t.id==current;}))current=-1;
        following=primary && current>=0;
    }
    // GAMEGYRO 8010bbb4..8010bf1c / GP3DSP 800c196c..800c1ce4.
    void animate(const std::vector<TargetProjection>& targets,bool space,int elapsed) {
        for(const auto& t:targets)if(t.id==pending) {
            auto axis=[&](int& value,int target) {
                const int difference=target-value;
                const int step=std::min(std::abs(difference),space?5:3)*elapsed/40;
                value+=difference>0?std::min(step,difference):-std::min(step,-difference);
            };
            axis(x,t.x);axis(y,t.y);break;
        }
    }
};
} // namespace woj::mission
