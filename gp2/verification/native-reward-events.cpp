// Feed the selected story rows from retail-reward-events.py on stdin.
#include "mission_files.hpp"

#include <iostream>
#include <stdexcept>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    static bool run(const MissionFiles& files,int story,int test,int reward,const std::vector<int>& trace) {
        Scenario s(files.script,files.objectives,files.profiles);
        if(s.flag(33))throw std::runtime_error("Reward already set");
        if(story!=9)for(auto& t:s.triggers)t.armed=false;
        s.fired.clear();
        int when=test>=10002?45000:story==9 || story==10?140732:41000;
        // Observe the clock via a timer appended to the reward event.
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{10000},{}});
        int last=story==4?14:story==9?9:story==10?19:story==12?62:story==21?18:story==23?57:32;
        s.triggers.at(last).actions.push_back({0,{timer}});
        s.action_clock_=41000;
        if(story==9 || story==10) {
            if(story==10) {
                s.actors.at(37).active=true;
                s.action_clock_=139000;
                s.activate(19);
            }
            if(!s.triggers.at(last).armed || s.triggers[last].test!=10 ||
               s.triggers[last].args.at(0)!=37)throw std::runtime_error("Missing destruction subscription");
            s.action_clock_=140732;
            s.actors[37].active=false;
            s.actors[37].destroyed=!test;
            s.actorConditionChanged(test?19:10,37);
        } else if(test>=10000) {
            const int mode=test-10000;
            const int trigger=story==12?61:32;
            const bool set=story==12;
            s.writeFlag(2,set);
            s.writeFlag(1,set==(mode==0));
            s.activate(trigger);
            if(mode) {
                if(!s.fired.empty() || !s.triggers[trigger].armed)return false;
                s.action_clock_=42500;
                s.writeFlag(1,set);
                if(!s.fired.empty() || s.flag(33))return false;
                if(mode>=2) {
                    s.action_clock_=45000;
                    auto& event=s.triggers[0];
                    event={0,{},{}};
                    if(mode==3)event.actions.push_back({1,{trigger}});
                    if(mode==4)event.actions.push_back({set?16u:15u,{1}});
                    s.activate(0);
                }
            }
        } else {
            int start=0;
            std::vector<int> ids;
            if(story==4) {start=12;ids={38,36,37};}
            if(story==12) {start=58;ids={20,21,22,23,31,32};}
            if(story==21) {start=18;ids={12,13,14,15,16,17,18,19,20,21};}
            if(story==23) {start=57;ids={7,8};}
            for(int i=0;i<int(ids.size());++i)s.actors.at(ids[i]).active=bool(test&(1<<i));
            s.activate(start);
        }
        return s.fired==trace && s.flag(33)==bool(reward) &&
               s.triggers[timer].armed==bool(reward) && (!reward || s.triggers[timer].due==when+10000);
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=3)throw std::runtime_error("Expected story number and import directory");
    const int story=std::stoi(argv[1]);
    const auto files=load_mission_files(argv[2]);
    const int count=story==4?8:story==9 || story==10?2:story==12?69:story==21?1024:
                    story==23?4:story==24?5:0;
    if(!count)throw std::runtime_error("Unexpected story");
    int failed=0;
    for(int row=0;row<count;++row) {
        const int index=story==12 && row>=64?10000+row-64:story==24?10000+row:row;
        int id,test,reward,n;
        if(!(std::cin>>id>>test>>reward>>n) || id!=story || test!=index ||
           reward<0 || reward>1 || n<0 || n>5)
            throw std::runtime_error("Missing or invalid PAL row");
        std::vector<int> trace(n);
        for(int& event:trace) {
            int clock;
            if(!(std::cin>>event>>clock) || event<0 || event>62 ||
               clock!=(index>=10002?45000:story==9 || story==10?140732:41000))
                throw std::runtime_error("Invalid PAL event");
        }
        if(!ScenarioProbe::run(files,story,test,reward,trace)) {
            std::cout<<"different "<<test<<"\n";
            ++failed;
        }
    }
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Extra PAL data");
    std::cout<<story<<" "<<failed<<" differences in "<<count<<" reward cases\n";
    return failed?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
