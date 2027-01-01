// Use the same B09 pilot for each supplied PAL visibility schedule.
// Only the callback clock, damage lifetime and loss delivery are compared.
#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    struct Turn { int clock,visible; };
    static void replay(Scenario s,const std::string& label,const std::vector<Turn>& turns,bool armed) {
        const int first=turns.front().clock,last=turns.back().clock;
        auto require=[&](bool pass,const char* what) {
            if(!pass)throw std::runtime_error(label+" "+what+" at "+std::to_string(s.source_clock()));
        };
        for(auto& t:s.triggers)t.armed=false;
        s.fired.clear();
        auto& a=s.actors.at(5);
        for(auto& other:s.actors)if(other.id!=5 && other.id!=s.player_id)other.active=false;
        if(!a.active)s.action({5,{5}});
        require(a.active && aircraft_role(a,s.player_id)==14 && a.hull>0,"transport");
        if(armed)s.activate(7);
        const auto count=[&] {
            const auto& registered=s.targetRegistry();
            return std::count(registered.begin(),registered.end(),5);
        };
        s.fields_=(std::uint64_t(first)*5+103)/104-1;
        s.clock=s.fields_*.02;
        s.has_steering_view_=false;
        s.prepare_aircraft(a,*s.world_);
        auto& c=a.steering;
        c.last_clock=int(s.source_clock());
        c.next_callback=first;
        c.motion.velocity={};
        a.arn_collision=false;
        s.damage(5,a.hull+1);
        require(a.lethal_stage==1 && count()==1,"impact");
        std::size_t index=0;
        while(index<turns.size()) {
            const auto turn=turns[index];
            require(c.next_callback==turn.clock,"pilot deadline");
            c.visible=turn.visible;
            const auto before=s.fields_;
            s.tick(.02,s.actors[s.player_id].position,s.world_);
            require(s.fields_==before+1,"field advance");
            const int now=std::lround(s.clock*1040);
            if(now>=turn.clock) {
                ++index;
                const int expected=index==1?22:turn.clock==last?21:26;
                require(c.state==expected && a.lethal_clock==first,"pilot state");
                if(index==2)require(a.death_until==first+5000,"threshold");
            }
            if(index==turns.size())break;
            require(a.active && !a.destroyed && count()==1 && s.failure_request_clock<0,"early loss");
            // Additional overkill must leave this transport registered.
            if(index==2 && a.hull==-1)s.damage(5,500);
        }
        require(!a.active && a.destroyed && count()==0 && !a.death_until,"final loss");
        require(s.failure_request_clock==(armed?last:-1),"failure clock");
        require(s.fired==(armed?std::vector<int>{7}:std::vector<int>{}),"failure count");
        require(!s.action_clock_,"leaked callback clock");
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO))return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session s(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    s.field(1);
    int total=0;
    for(int i=0;i<111;++i) {
        std::string label;
        int n,first,last;
        if(!(std::cin>>label>>n>>first>>last) || n<21 || n>101 || first<1000 || first>1000000 ||
           last<first+5000 || last>=first+5250)return 2;
        std::vector<ScenarioProbe::Turn> turns(n);
        int due=first;
        for(auto& t:turns) {
            if(!(std::cin>>t.clock>>t.visible) || t.clock!=due || (t.visible!=0 && t.visible!=1))return 2;
            due+=t.visible?50:250;
        }
        if(turns.back().clock!=last || turns[n-2].clock>=first+5000)return 2;
        for(bool armed:{true,false})ScenarioProbe::replay(s.scenario,label,turns,armed);
        total+=n;
    }
    if(!(std::cin>>std::ws).eof() || total!=6400)return 2;
    std::cout<<"111 schedules, 6400 turns with E7 armed and again with E7 inactive\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
