// Feed the unedited rows from retail-turret-effects.py on standard input.
#include "placed_turret.hpp"
#include "turret-effects.hpp"
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

int main() try {
    using namespace woj::mission;
    std::string mission;
    int index,raw,row,space,hp,spawned,mode,expected;
    unsigned flags,seed,last;
    int rows=0,total=0;
    std::map<std::pair<std::string,int>,unsigned> modes;
    std::set<int> types;
    while(std::cin>>mission) {
        if(!(std::cin>>index>>raw>>row>>flags>>space>>hp>>spawned>>mode>>seed>>expected>>last))
            throw std::runtime_error("Truncated row");
        if(placed_turret_row(raw)!=row || mode<0 || mode>=8)
            throw std::runtime_error("Unknown turret or mode");
        auto& seen=modes[{mission,index}];
        if(seen&(1u<<mode))throw std::runtime_error("Duplicate control");
        seen|=1u<<mode;
        types.insert(row);
        const auto& spec=placed_turret_rows.at(row);
        if(spec.flags!=flags || spec.hull*(space && row==2?3:1)!=hp)
            throw std::runtime_error("Turret table mismatch");
        int count=0;
        turret_effects(spec.flags,mode!=7,mode%2,mode>=6,[&] {
            ++count;
            steering::next_random(seed);
        });
        if(count!=expected || seed!=last)
            throw std::runtime_error("Draw count or seed mismatch");
        total+=count;
        ++rows;
    }
    if(!std::cin.eof() || rows!=3024 || modes.size()!=378 || types.size()!=13)
        throw std::runtime_error("Incomplete coverage");
    std::cout<<modes.size()<<" turrets, "<<types.size()<<" rows, "<<rows<<" cases, "<<total<<" draws\n";
    return 0;
} catch(const std::exception& ex) {
    std::cerr<<ex.what()<<'\n';
    return 1;
}
