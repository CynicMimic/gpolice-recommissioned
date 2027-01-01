// Controlled PAL comparisons use Movie 1's transport after field 594.
// Separately check the uninterrupted native movie and its real E18 action.
#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    static void test(Scenario s,int hit,int damage,int hidden) {
        const auto& world=*s.world_;
        auto& a=s.actors.at(18);
        auto& c=a.steering;
        auto registered=[&] {
            const auto& v=s.targetRegistry();
            return std::count(v.begin(),v.end(),18);
        };
        if(!a.active || a.hull!=800 || aircraft_role(a,s.player_id)!=14 || c.type!=132 ||
           c.next_callback!=12400 || !s.triggers.at(18).armed || registered()!=1)
            throw std::runtime_error("Wrong Movie 1 transport or deadline");
        // Append a timer to the real subscription so its source clock is observable.
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{10000},{}});
        s.triggers.at(18).actions.push_back({0,{timer}});
        s.fired.clear();
        while(c.next_callback<hit)s.steer_aircraft(a,world,c.next_callback,true);
        const int first=c.next_callback;
        s.action_clock_=hit;
        s.damage(18,damage,12);
        s.action_clock_.reset();
        if(a.hull!=800-damage || c.state!=0 || !a.active || registered()!=1 || !s.fired.empty())
            throw std::runtime_error("Premature transport loss");
        int when=first;
        for(int i=0;i<=100;++i) {
            if(c.next_callback!=when || (i<2 && !s.queued_aircraft(a,world)) ||
               (i>=2 && (!s.movie_transport(a) || !c.crash.active)))
                throw std::runtime_error("Lost scheduled transport");
            c.visible=i!=hidden;
            s.steer_aircraft(a,world,when,true);
            if(when>=first+5000) {
                if(c.state!=21 || a.active || !a.destroyed || registered() ||
                   s.fired!=std::vector<int>{18} || !s.triggers[timer].armed ||
                   s.triggers[timer].due!=when+10000)
                    throw std::runtime_error("Wrong E18 notification");
                std::cout<<hit<<' '<<damage<<' '<<hidden<<' '<<first<<' '<<when<<'\n';
                return;
            }
            if(c.state!=(i?26:22) || a.lethal_clock!=first || !a.active || a.destroyed ||
               a.hull!=-1 || registered()!=1 || !s.fired.empty())
                throw std::runtime_error("Unexpected pilot state");
            if(!i) {
                s.action_clock_=first+26;
                s.damage(18,900,12);
                s.action_clock_.reset();
                if(a.hull!=-901 || !a.active || !s.fired.empty() || registered()!=1)
                    throw std::runtime_error("Transport broke up between turns");
            }
            when+=c.visible?50:250;
        }
        throw std::runtime_error("Missing transport loss");
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    const auto& s=session.scenario;
    for(int field=1;field<=594;++field)session.field(0);
    const auto initial=s;
    for(int field=595;field<=1972;++field) {
        session.field(0);
        const auto& a=s.actors.at(18);
        const int losses=int(std::count(s.fired.begin(),s.fired.end(),18));
        if(losses!=(field>=847) || (field==605 && (a.hull!=-178 || a.steering.state!=0)) ||
           (field==606 && (a.lethal_clock!=12600 || a.steering.state!=22)) ||
           (field==609 && (a.death_until!=17600 || a.steering.state!=26)) ||
           (field==846 && (!a.active || a.steering.next_callback!=17600)) ||
           (field==847 && (a.active || !a.destroyed || a.steering.state!=21)) ||
           (s.cinematic_end_clock>=0)!=(field>=1250) ||
           (s.result==MissionResult::success)!=(field==1972))
            throw std::runtime_error("Movie 1 diverged at field "+std::to_string(field));
    }
    for(int clock:{12355,12399,12401,12584})for(int damage:{800,852,1201})
        for(int hidden:{-1,0,98,99})ScenarioProbe::test(initial,clock,damage,hidden);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
