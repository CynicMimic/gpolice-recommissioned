#include "placement-window.hpp"
#include "steering.hpp"
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

int main(int argc,char** argv) try {
    const bool include_zero=argc==2 && std::string(argv[1])=="--zero-hull";
    if(argc!=1 && !include_zero)return 2;
    using namespace woj::mission;
    const std::map<char,PlacementAction> action={
        {'K',PlacementAction::kill},{'S',PlacementAction::disappear},
        {'B',PlacementAction::blast},{'D',PlacementAction::hit},
        {'H',PlacementAction::hit},{'P',PlacementAction::hit}};
    int tests=0,steps=0,total=0,notifications=0;
    std::string mission;
    int zero_contacts=0;
    std::map<std::pair<std::string,int>,std::set<std::string>> seen;
    while(std::cin>>mission) {
        int id,spawned,registered,maximum,hull,n;
        unsigned seed;
        if(!(std::cin>>id>>spawned>>registered>>maximum>>hull>>seed>>n) ||
           registered!=1 || hull<0 || hull>maximum || n<1 || n>4)
            throw std::runtime_error("Invalid placement");
        PlacementWindow window{hull,0};
        std::string commands;
        for(int i=0;i<n;++i) {
            char code;
            int amount,after,expected,count=0;
            unsigned clock,due,last;
            if(!(std::cin>>code>>amount>>clock>>after>>due>>expected>>last))
                throw std::runtime_error("Truncated placement control");
            commands+=code;
            int used=window.apply(action.at(code),amount,clock,[&] {
                ++count;
                steering::next_random(seed);
            });
            if(window.hull!=after || window.due!=due || used!=count || count!=expected || seed!=last)
                throw std::runtime_error("Unexpected damage, timer or effect");
            total+=count;
            ++steps;
        }
        int losses;
        if(!(std::cin>>losses) || losses!=int(window.due!=0))
            throw std::runtime_error("Unexpected scheduled notification");
        if(!seen[{mission,id}].insert(commands).second)throw std::runtime_error("Duplicate case");
        if(!maximum && commands.find_first_of("HB")!=std::string::npos)++zero_contacts;
        notifications+=losses;
        ++tests;
    }
    if(!std::cin.eof() || seen.size()!=568 || tests!=(include_zero?4222:2934) ||
       zero_contacts!=(include_zero?1288:0))
        throw std::runtime_error("Missing controls");
    std::cout<<tests<<" cases, "<<steps<<" steps, "<<total<<" draws, "<<notifications<<" removals\n";
    return 0;
} catch(const std::exception& ex) {
    std::cerr<<ex.what()<<'\n';
    return 1;
}
