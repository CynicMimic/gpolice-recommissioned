// Compare immediate retail Active and Inactive conditions with the original event table.
#include "session.hpp"
#include <iostream>
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace woj::mission {
struct ScenarioProbe {
    static int losses(Scenario s,int count) {
        for(auto& event:s.triggers)event.armed=false;
        int different=0;
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{10000},{}});
        if(s.objects.at(0).kind!=-3)throw std::runtime_error("Missing subject placeholder");
        for(int k=0;k<count;++k) {
            int number,id,others,silent,clock,expected;
            if(!(std::cin>>number>>id>>others>>silent>>clock>>expected))
                throw std::runtime_error("Invalid loss");
            auto& t=s.triggers.at(number);
            if(t.test!=19)throw std::runtime_error("Missing inactive subscription");
            const auto& members=s.members(t.args.at(0));
            if(std::find(members.begin(),members.end(),id)==members.end())
                throw std::runtime_error("Unknown subject");
            for(int member:members)s.actors.at(member).active=others;
            auto& a=s.actors.at(id);
            a.active=false;
            a.destroyed=!silent;
            s.fired.clear();
            s.action_clock_=clock;
            s.mission_variables.at(0)=-3;
            t.armed=true;
            // Measure subject with a variable and the incoming time with a timer.
            t.actions={{47,{0,1}},{0,{timer}}};
            s.removePlaced(a);
            if(expected==-2)different+=!t.armed || !s.fired.empty() || s.triggers[timer].armed;
            else different+=t.armed || s.fired.size()!=1 || s.fired.front()!=number ||
                            s.mission_variables[0]!=expected || !s.triggers[timer].armed ||
                            s.triggers[timer].due!=clock+10000;
            t.armed=s.triggers[timer].armed=false;
        }
        return different;
    }

    static int history(Scenario s,int count) {
        for(auto& t:s.triggers)t.armed=false;
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{10000},{}});
        int different=0;
        for(int k=0;k<count;++k) {
            int event,clock,mode,actor,silent,member,expected;
            std::uint64_t mask;
            if(!(std::cin>>event>>clock>>mode>>mask>>actor>>silent>>member>>expected))
                throw std::runtime_error("Invalid history entry");
            auto& t=s.triggers.at(event);
            if(t.test!=19 || t.args.at(1)!=mode)
                throw std::runtime_error("Unexpected Inactive condition");
            std::vector<int> ids;
            for(int id:s.members(t.args.at(0)))
                if(std::find(ids.begin(),ids.end(),id)==ids.end())ids.push_back(id);
            if(ids.empty() || ids.size()>63 || mask>>ids.size())
                throw std::runtime_error("Invalid membership mask");
            for(unsigned i=0;i<ids.size();++i)s.actors.at(ids[i]).active=!(mask>>i & 1);
            s.event_first=s.event_second=s.player_id;
            s.action_clock_=clock;
            s.fired.clear();
            s.mission_variables.at(0)=-3;
            t.actions={{47,{0,1}},{0,{timer}}};
            if(actor<0) {
                s.activate(event);
            } else {
                if(int(std::find(ids.begin(),ids.end(),actor)!=ids.end())!=member)
                    throw std::runtime_error("Unexpected removed actor");
                auto& a=s.actors.at(actor);
                a.active=false;
                a.destroyed=!silent;
                t.armed=true;
                s.removePlaced(a);
            }
            const auto& after=s.triggers[timer];
            if(expected==-2)different+=!t.armed || !s.fired.empty() || after.armed;
            else different+=t.armed || s.fired.size()!=1 || s.fired.front()!=event ||
                            s.mission_variables[0]!=expected || !after.armed || after.due!=clock+10000;
            t.armed=s.triggers[timer].armed=false;
        }
        return different;
    }

    static int check(Scenario s,int count,bool active) {
        for(auto& event:s.triggers)event.armed=false;
        int different=0;
        for(int k=0;k<count;++k) {
            unsigned event,mode,n;
            if(!(std::cin>>event>>mode>>n) || !n || n>63)
                throw std::runtime_error("Invalid group");
            auto& t=s.triggers.at(event);
            std::vector<int> group(n),unique;
            for(auto& id:group) {
                std::cin>>id;
                if(std::find(unique.begin(),unique.end(),id)==unique.end())unique.push_back(id);
            }
            if(t.test!=(active?16:19) || unsigned(t.args.at(1))!=mode || group!=s.members(t.args.at(0)))
                throw std::runtime_error("Event operands differ");
            std::uint64_t mask;
            int subject;
            if(!(std::cin>>mask>>subject) || mask>>unique.size())throw std::runtime_error("Invalid mask");
            for(unsigned i=0;i<unique.size();++i)s.actors.at(unique[i]).active=bool(mask>>i & 1)==active;
            s.fired.clear();
            s.event_first=s.event_second=s.player_id;
            t.armed=false;
            t.actions.clear();
            s.activate(event);
            if(subject==-2)different+=!t.armed || !s.fired.empty();
            else different+=t.armed || s.fired.size()!=1 || s.fired.front()!=int(event) ||
                            s.event_first!=subject || s.event_second!=-1;
            t.armed=false;
        }
        return different;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    bool removals=argc==3 && std::string(argv[2])=="--removals";
    bool active=argc==3 && std::string(argv[2])=="--active";
    bool history=argc==3 && std::string(argv[2])=="--history";
    if(argc!=2 && !removals && !active && !history)return 2;
    int count,total=0,differences=0;
    std::string level;
    while(std::cin>>level>>count) {
        if(level.find_first_not_of("storybnu-0123456789")!=std::string::npos || count<=0)return 2;
        const auto f=load_mission_files(std::filesystem::path(argv[1])/level);
        Scenario s(f.script,f.objectives,f.profiles);
        int misses=history?ScenarioProbe::history(std::move(s),count):
                   removals?ScenarioProbe::losses(std::move(s),count):
                            ScenarioProbe::check(std::move(s),count,active);
        std::cout<<level<<" "<<count<<" "<<misses<<"\n";
        total+=count;
        differences+=misses;
    }
    std::cout<<total<<" cases "<<differences<<" differences\n";
    return differences || !total || !std::cin.eof();
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
