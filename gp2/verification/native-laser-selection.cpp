// Compare records emitted by retail-laser-selection.py. Each record ends
// with the spawned (effect, type) pairs, if any.
#include "armament.hpp"

#include <iostream>
#include <sstream>
#include <string>

using namespace woj::mission;

int main() {
    PlayerInventory inv;
    Armament arms;
    int cases=0,steps=0;
    std::string line;
    while(std::getline(std::cin,line)) {
        std::istringstream row(line);
        char op;
        if(!(row>>op))return 2;
        if(op=='A') {
            int model;
            bool custom;
            std::vector<int> grant(15);
            if(!(row>>model>>custom))return 3;
            for(auto& n:grant)if(!(row>>n))return 4;
            inv.configure(model);
            inv.custom_gyro=custom;
            arms=Armament{};
            arms.clock=90000;
            arms.rearm(inv,grant,false,true);
            ++cases;
            continue;
        }
        int mask;
        if(op!='T' || !(row>>mask))return 5;
        const bool previous=mask==0x10000;
        arms.update(inv,340,mask&0x8000,mask&0x10,mask&0x200,-1,1,previous);
        const int raw=inv.secondary;
        inv.resolve_secondary();
        std::ostringstream actual;
        actual<<"T "<<mask<<' '<<raw<<' '<<inv.secondary<<' '<<inv.primary;
        auto preview=inv;
        for(int i=0;i<4;++i) {
            actual<<' '<<preview.secondary;
            preview.next_preview();
        }
        actual<<' '<<inv.slots[5]<<' '<<inv.slots[6];
        for(const auto& q:arms.requests)actual<<' '<<int(q.effect)<<' '<<q.type;
        ++steps;
        if(actual.str()!=line) {
            std::cerr<<"Laser selection case "<<cases<<", field "<<steps<<"\n"
                     <<"Observed "<<actual.str()<<"\nExpected "<<line<<"\n";
            return 6;
        }
    }
    if(cases!=24 || steps!=240)return 7;
    std::cout<<"Matched 96 PAL gyro and 144 GPed loadout steps, including both cycle directions\n";
}
