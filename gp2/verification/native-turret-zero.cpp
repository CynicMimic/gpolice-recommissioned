// Registered contacts and controlled selection only. Feed retail-turret-zero.py --native rows by story.
#include "mission_files.hpp"
#include "target_acquisition.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    static bool acquired(const Scenario& scenario,int id,bool visible) {
        const auto& a=scenario.actors.at(id);
        TargetAcquisition lock;
        std::vector<TargetProjection> projections;
        for(int target:scenario.targetRegistry())
            if(target==id && a.active && !a.destroyed && a.model && a.radius>0)
                projections.push_back({id,160,128,100000,visible,false});
        lock.select(projections,false,false,160,128);
        return lock.current==id && lock.pending<0;
    }

    static bool run(const MissionFiles& files,int id,int count,int spawn,int initial,int zero,int lost) {
        Scenario s(files.script,files.objectives,files.profiles);
        const auto& a=s.actors.at(id);
        if(!a.active) s.action({5,{id}});
        if(!a.active || a.actor_class!=5 || a.hull!=initial)
            throw std::runtime_error("Wrong turret placement");
        bool ok=acquired(s,id,true) && !acquired(s,id,false);
        int hull=initial,previous=0;
        bool boundary=false;
        for(int i=0;i<count;++i) {
            int clock,amount;
            if(!(std::cin>>clock>>amount) || clock<=previous || clock>1000000 || amount<=0 || amount>initial)
                throw std::runtime_error("Invalid direct contact");
            previous=clock;
            while(s.source_clock()<unsigned(clock))++s.fields_;
            if(s.source_clock()!=unsigned(clock))throw std::runtime_error("Not a field clock");
            s.clock=s.fields_*.02;
            s.damage(id,amount);
            hull-=amount;
            if((clock==zero)!=(hull==0) || (clock==lost)!=(hull<0))
                throw std::runtime_error("Unexpected contact sequence");
            boundary|=hull==0;
            const auto& registry=s.targetRegistry();
            bool live=hull>=0;
            ok=ok && a.active==live && a.destroyed!=live && a.hull==std::max(0,hull) &&
               std::count(registry.begin(),registry.end(),id)==int(live) &&
               acquired(s,id,true)==live && !acquired(s,id,false);
        }
        if(!boundary || previous!=(lost?lost:zero) || (spawn!=0 && spawn!=1))
            throw std::runtime_error("Missing terminal observation");
        return ok;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=3)throw std::runtime_error("Expected story and imported assets");
    const auto files=load_mission_files(argv[2]);
    const int story=std::stoi(argv[1]);
    int rows=0,bad=0,number;
    while(std::cin>>number) {
        int id,count,spawn,initial,zero,lost;
        if(number!=story || !(std::cin>>id>>count>>spawn>>initial>>zero>>lost) ||
           count<1 || count>40 || initial<1 || initial>4000 || zero<1 || lost<0)
            throw std::runtime_error("Malformed turret input");
        const bool ok=ScenarioProbe::run(files,id,count,spawn,initial,zero,lost);
        std::cout<<story<<" "<<id<<" "<<count<<" "<<(ok?"match":"different")<<"\n";
        ++rows;
        if(!ok)++bad;
    }
    if(!std::cin.eof() || rows!=(story==6?2:1))throw std::runtime_error("Wrong row count");
    return bad?1:0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<"\n";
    return 2;
}
