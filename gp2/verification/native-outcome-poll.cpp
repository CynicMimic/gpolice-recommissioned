// Stock script requests. Feed the text rows from retail-outcome-poll.py.
#include "scenario.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void custom(bool fail) {
        Scenario s;
        s.player_id=0;
        s.actors.resize(1);
        s.objects.resize(1);
        s.custom_required=1<<2;
        s.use_authored_conditions();
        s.action({12,{}});
        if(s.success_request_clock>=0)throw std::runtime_error("missing required objective ignored");
        if(fail)s.action({11,{2}});
        s.action({10,{2}});
        s.action({12,{}});
        s.tick(.26,{});
        if(fail ? (s.failure_scene_clock!=250 || s.success_request_clock>=0) :
                  (s.success_scene_clock!=250 || s.failure_request_clock>=0))
            throw std::runtime_error("custom objective or authored poll period changed");
    }

    static void replay(const std::string& sequence,const std::string& expected) {
        Scenario s;
        s.player_id=0;
        s.actors.resize(1);
        s.objects.resize(1);
        unsigned now=0;
        if(sequence.size()!=expected.size())throw std::runtime_error("incomplete phase row");
        for(std::size_t i=0;i<sequence.size();++i) {
            const char op=sequence[i];
            if(op=='p' || op=='b') {
                now+=500;
                while(s.source_clock()<now && s.result==MissionResult::flying)
                    s.tick(.02,{},nullptr,op=='b');
            } else {
                s.action_clock_=now;
                if(op=='f')s.action({11,{2}});
                else if(op=='c')s.action({10,{2}});
                else if(op=='s')s.action({12,{}});
                else throw std::runtime_error("bad action");
                s.action_clock_.reset();
            }
            const char phase=s.success_scene_clock>=0?'4':s.failure_scene_clock>=0?'5':'1';
            if(phase!=expected[i] || s.result!=MissionResult::flying)
                throw std::runtime_error("phase mismatch in "+sequence+" at step "+std::to_string(i+1));
        }
        const int start=std::max(s.success_scene_clock,s.failure_scene_clock);
        if(start<0)throw std::runtime_error("missing end phase");
        while(s.source_clock()<unsigned(start+15000)) {
            if(s.result!=MissionResult::flying)throw std::runtime_error("tail ended early");
            s.tick(.02,{});
        }
        if(s.result!=(expected.back()=='4'?MissionResult::success:MissionResult::failure))
            throw std::runtime_error("wrong result after "+sequence);
    }
};
}
int main() try {
    int n=0;
    std::string sequence,expected;
    while(std::cin>>sequence>>expected) {
        woj::mission::ScenarioProbe::replay(sequence,expected);
        ++n;
    }
    if(!std::cin.eof() || n!=12)throw std::runtime_error("incomplete poll trace");
    woj::mission::ScenarioProbe::custom(false);
    woj::mission::ScenarioProbe::custom(true);
    std::cout<<n<<" PAL request sequences and native outcome tails matched\n";
    std::cout<<"two custom objective controls passed\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
