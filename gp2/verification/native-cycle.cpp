#include "armament.hpp"

#include <iostream>
#include <limits>

using namespace woj::mission;

int main() {
    PlayerInventory inv;
    Armament weapons;
    int starts=0, steps=0, diffs=0;
    char op;
    while(std::cin>>op) {
        if(op=='A') {
            int model;
            if(!(std::cin>>model))return 2;
            inv.configure(model);
            weapons=Armament{};
            weapons.clock=0;
            weapons.primary_refill=weapons.epp_refill=std::numeric_limits<int>::max();
            std::cin>>inv.primary>>inv.secondary;
            for(unsigned i=0;i<inv.count;++i)std::cin>>inv.slots[i];
            if(!std::cin)return 3;
            ++starts;
            continue;
        }
        if(op=='R') {
            bool opening;
            std::vector<int> row(15);
            std::cin>>opening;
            for(int& n:row)std::cin>>n;
            weapons.rearm(inv,row,false,opening);
            // The second controlled order explicitly runs the HUD before
            // the controller, independently of mission event timing.
            if(!opening)inv.resolve_secondary();
        } else if(op=='D') {
            inv.resolve_secondary();
        } else if(op=='T') {
            int elapsed,raw;
            bool next;
            if(!(std::cin>>elapsed>>next>>raw))return 4;
            weapons.update(inv,elapsed,false,false,next,-1);
            if(inv.secondary!=raw) {
                std::cerr<<"Raw selector on row "<<starts+steps+1<<": "<<inv.secondary<<" vs "<<raw<<"\n";
                ++diffs;
            }
            if(inv.vehicle==PlayerVehicle::corsair || inv.secondary>0)inv.resolve_secondary();
            if(!weapons.requests.empty())return 5;
        } else return 6;
        int selected, queued, requested, last;
        if(!(std::cin>>selected>>queued>>requested>>last))return 7;
        ++steps;
        if(selected!=inv.secondary || queued!=weapons.queued_cycles ||
           requested!=inv.cycle_requested || last!=weapons.cycle_last) {
            std::cerr<<"Row "<<starts+steps<<" selected, queued, requested, last   "
                     <<inv.secondary<<' '<<weapons.queued_cycles<<' '<<inv.cycle_requested<<' '<<weapons.cycle_last
                     <<" vs "<<selected<<' '<<queued<<' '<<requested<<' '<<last<<"\n";
            ++diffs;
        }
    }
    std::cout<<starts<<" sequences, "<<steps<<" cycle and HUD steps, "<<diffs<<" differences\n";
    if(!std::cin.eof() || starts!=294 || steps!=2696 || diffs)return 8;

    // An active escort makes the first and second steps distinguishable
    // even for the single seeker load at a registered berth.
    for(bool docking:{false,true}) {
        inv.configure(3038);
        inv.update_support(true,false);
        std::vector<int> grant(15);grant[2]=10;
        weapons=Armament{};
        weapons.rearm(inv,grant,docking,false);
        weapons.update(inv,20,false,false,false,-1);
        if(inv.secondary!=2 || inv.slots[2]!=10 || inv.slots[13]!=1)return 13;
    }
    // Previous weapon is a native binding. It replaces a queued forward
    // press and skips unavailable orbital EPP when searching backwards.
    inv.configure(953);
    inv.slots[4]=3;
    inv.slots[6]=1;
    inv.secondary=6;
    weapons=Armament{};
    weapons.cycle_last=weapons.clock;
    weapons.update(inv,20,false,false,true,-1);
    weapons.update(inv,20,false,false,false,-1,1,true);
    weapons.update(inv,260,false,false,false,-1);
    if(inv.secondary!=4 || weapons.queued_cycles || inv.slots[5]!=-1)return 9;
    inv.secondary=5;
    weapons.update(inv,300,false,true,false,-1);
    if(!weapons.requests.empty() || inv.slots[5]!=-1)return 10;
    inv.slots[5]=0;
    inv.resolve_secondary();
    if(inv.secondary!=5)return 11;
    weapons.update(inv,301,false,false,false,-1);
    if(inv.secondary!=5 || inv.slots[5]!=1)return 12;
    std::cout<<"Native reverse selection, disabled EPP and empty EPP recharge passed\n";
}
