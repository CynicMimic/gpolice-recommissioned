// Compare the real Scenario dispatcher with retail-flag-dispatch.py.
#include "session.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    static bool check(Scenario s,int id,int kind,int bit,int mode,int value,int caller,
                      int clock,int end,bool expected) {
        for(auto& t:s.triggers)t.armed=false;
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{10000},{}});
        auto& listener=s.triggers.at(id);
        auto& parent=s.triggers.at(caller);
        if(listener.test!=kind || listener.args.at(0)!=bit || s.objects.at(0).kind!=-3 ||
           s.objects.at(1).kind!=-4 || id==caller)
            throw std::runtime_error("Unexpected flag or subject");
        // The variables and timer expose both subjects and the callback
        // clock, including when a list registers a listener mid-write.
        listener.actions={{47,{0,1}},{47,{1,2}},{0,{timer}}};
        parent.test=0;
        parent.actions.clear();
        const int start=mode<=1?value:1-value;
        s.writeFlag(bit,start);
        s.fired.clear();
        s.mission_variables.at(0)=s.mission_variables.at(1)=-3;
        s.event_first=s.event_second=s.player_id;
        s.action_clock_=clock;
        std::vector<int> fired;
        if(mode==0)s.activate(id);
        else {
            listener.armed=mode==1 || mode==2;
            auto write=[&](int v){parent.actions.push_back({unsigned(16-v),{bit}});};
            auto arm=[&]{parent.actions.push_back({0,{id}});};
            if(mode==2){write(start);write(value);}
            if(mode==3){write(value);arm();write(start);}
            if(mode==4){arm();write(start);write(value);}
            fired.push_back(caller);
            s.activate(caller);
        }
        if(expected)fired.push_back(id);
        return s.fired==fired && s.flag(bit)==bool(end) && listener.armed!=expected &&
            s.mission_variables[0]==(expected?-1:-3) && s.mission_variables[1]==(expected?-1:-3) &&
            s.triggers[timer].armed==expected && (!expected || s.triggers[timer].due==clock+10000);
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)return 2;
    int count=0,total=0,programs=0;
    std::array<int,5> differences{};
    std::string name;
    while(std::cin>>name>>count) {
        if(name.size()!=8 || (name.substr(0,6)!="story-" && name.substr(0,6)!="bonus-") ||
           name.find_first_not_of("0123456789",6)!=std::string::npos || count<1 || count>760)return 2;
        const auto files=load_mission_files(std::filesystem::path(argv[1])/name);
        Scenario s(files.script,files.objectives,files.profiles);
        for(int i=0;i<count;++i) {
            int id,kind,bit,mode,value,caller,clock,end,expected;
            if(!(std::cin>>id>>kind>>bit>>mode>>value>>caller>>clock>>end>>expected) ||
               mode<0 || mode>4 || (kind!=17 && kind!=18) || value<0 || value>1 ||
               bit<0 || bit>=64 || clock!=77000+id || expected<0 || expected>1)return 2;
            if(!ScenarioProbe::check(s,id,kind,bit,mode,value,caller,clock,end,expected))
                ++differences[mode];
        }
        total+=count;
        ++programs;
    }
    if(!std::cin.eof() || programs!=21 || total!=760)return 2;
    std::cout<<programs<<" programs "<<total<<" cases, differences by mode";
    bool failed=false;
    for(int n:differences) {std::cout<<" "<<n;failed|=n!=0;}
    std::cout<<"\n";
    return failed;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 2;
}
