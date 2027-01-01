#include "vehicle.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

int main() {
    int kind, model, constructors=0, cases=0;
    while(std::cin >> kind >> model) {
        PlayerInventory inv;
        inv.configure(model);
        if(kind==0 && model==953) {
            for(unsigned i=0;i<inv.count;++i) {
                int amount;
                if(!(std::cin >> amount) || inv.slots[i]!=amount)return 2;
            }
            ++constructors;
        } else if(kind==1) {
            int wing, team, selected, prior, escort_slot, team_slot, after;
            if(!(std::cin >> wing >> team >> selected >> prior >> escort_slot >> team_slot >> after))return 3;
            const int first=model==953?6:model==3483?7:model==782?4:13;
            inv.secondary=selected;
            for(unsigned i=first;i<inv.count;++i)inv.slots[i]=prior;
            const auto original=inv.slots;
            inv.update_support(wing,team);
            for(int i=0;i<first;++i)if(inv.slots[i]!=original[i])return 4;
            if(inv.slots[first]!=escort_slot || (model!=953 && inv.slots[first+1]!=team_slot)
               || inv.secondary!=after) {
                std::cerr<<"Support mismatch on model "<<model<<", row "<<cases<<"\n";
                return 5;
            }
            ++cases;
        } else return 6;
    }
    if(!std::cin.eof() || constructors!=1 || cases!=240)return 7;
    std::cout<<constructors<<" Corsair initial loadout and "<<cases<<" PAL support cases matched\n";
}
