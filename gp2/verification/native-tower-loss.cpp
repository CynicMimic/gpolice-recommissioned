// Compare real S25 E11/E13 script actions with retail-tower-loss.py.
// This supplies contact times directly. It does not simulate aiming or steering.
#include "mission_files.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static int check(const MissionFiles& files) {
        Scenario s(files.script,files.objectives,files.profiles);
        s.fired.clear();
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{10000},{}});
        s.triggers.at(13).actions.push_back({0,{timer}});
        s.fields_=0;
        while(s.source_clock()<262808)++s.fields_;
        s.clock=s.fields_*.02;
        if(s.source_clock()!=262808 || !s.actors.at(10).active || !s.actors.at(11).active)
            throw std::runtime_error("Missing opening escorts or wrong clock");
        s.action_clock_=262808;
        s.fire(11);
        s.action_clock_.reset();
        if(!s.triggers.at(13).armed || s.triggers.at(13).test!=19)
            throw std::runtime_error("Missing E13");
        s.fired.clear();
        int errors=0;
        for(int i=0;i<90;++i) {
            int time,id,amount,before,lost,due;
            if(!(std::cin>>time>>id>>amount>>before>>lost>>due) || id<12 || id>20 ||
               (amount!=200 && amount!=450) || time<262808 || time>404518 ||
               (i==89?due!=404518:due!=0))
                throw std::runtime_error("Invalid PAL contact");
            while(s.source_clock()<unsigned(time))++s.fields_;
            if(s.source_clock()!=unsigned(time))throw std::runtime_error("Invalid field clock");
            s.clock=s.fields_*.02;
            auto& a=s.actors.at(id);
            bool ok=a.active && a.actor_class==5 && a.hull==before;
            s.damage(id,amount);
            int n=0;
            for(int j=12;j<=20;++j)n+=!s.actors.at(j).active;
            ok=ok && a.active==(before>=amount) && n==lost && a.hull==std::max(0,before-amount);
            if(!due)ok=ok && s.fired.empty();
            else {
                ok=ok && s.fired.size()==1 && s.fired[0]==13 && s.triggers[timer].due==due+10000;
                for(int j=34;j<=40;++j)ok=ok && s.actors.at(j).active;
            }
            std::cout<<time<<" "<<id<<" "<<(ok?"match":"different")<<"\n";
            errors+=!ok;
        }
        if(!(std::cin>>std::ws).eof())throw std::runtime_error("Trailing rows");
        return errors?1:0;
    }
};
}

int main(int argc,char** argv) try {
    if(argc!=2)throw std::runtime_error("Expected S25 import");
    return woj::mission::ScenarioProbe::check(woj::mission::load_mission_files(argv[1]));
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
