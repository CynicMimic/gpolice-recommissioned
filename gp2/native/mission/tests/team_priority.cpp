#include "../team_defense.hpp"
#include <iostream>
#include <map>
int main() {
    using namespace woj::mission::steering;
    int count,selected,amount;
    while(std::cin>>count>>selected>>amount) {
        std::vector<TeamThreat> threats;std::map<int,int> strength;
        for(int i=0;i<count;++i){int id,power,priority;std::cin>>id>>power>>priority;threats.push_back({id,0,priority});strength[id]=power;}
        std::vector<int> targets(selected);for(int& id:targets)std::cin>>id;
        boost_threats(threats,targets,amount);rank_threats(threats,[&](int id){return strength[id];});
        bool first=true;for(const auto& t:threats){if(!first)std::cout<<' ';first=false;std::cout<<t.actor<<' '<<t.priority;}std::cout<<'\n';
    }
}
