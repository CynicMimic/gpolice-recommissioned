// Feed rows from retail-turret-score.py for the imported mission only.
#include "session.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace woj::mission {
struct ScenarioProbe {
    int cases=0,strength=0,life=0,stream=0,counters=0,profiles=0;
    void replay(Scenario s,int id,bool blast,bool visible,int hp,unsigned seed,unsigned end) {
        for(auto& e:s.triggers)e.armed=false;
        auto world=*s.world_;
        s.world_=&world;
        auto& a=s.actors.at(id);
        if(!a.active)s.action({5,{id}});
        if(a.actor_class!=5 || !a.active || hp!=a.hull || !hp || hp%4)
            throw std::runtime_error("Unexpected turret");
        a.steering.visible=visible;
        s.enemy_kills=23;
        s.civilian_kills=35;
        s.steering_random_=seed;
        profiles+=bool(a.steering.profile_flags&3);
        ++cases;
        for(int i=0;i<2;++i) {
            s.action_clock_=74001+i;
            s.damage(id,i?1:hp/(blast?4:1),s.player_id,false,blast);
            strength+=!i && a.hull!=0;
            life+=a.active!=(i==0);
            stream+=s.steering_random_!=(i?end:seed);
            counters+=s.enemy_kills!=23 || s.civilian_kills!=35;
        }
    }
    void test(const Scenario& s) {
        if(!s.world_ || !s.world_->retail)throw std::runtime_error("Expected a retail world");
        std::string mission;
        int id,hp,draws;
        bool blast,visible,space;
        unsigned seed,end;
        while(std::cin>>mission) {
            if(!(std::cin>>id>>blast>>visible>>space>>hp>>seed>>draws>>end) ||
               space!=s.world_->space || (visible ? draws!=50 && draws!=55 && draws!=60 : draws!=17))
                throw std::runtime_error("Bad score row");
            replay(s,id,blast,visible,hp,seed,end);
        }
        if(!cases || !std::cin.eof())throw std::runtime_error("No valid input");
    }
};
}
int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO))return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    session.field(1);
    ScenarioProbe q;
    q.test(session.scenario);
    std::cout<<q.cases<<" cases "<<q.profiles<<" profiles "<<q.strength<<" strength "
             <<q.life<<" life "<<q.stream<<" stream "<<q.counters<<" counters\n";
    return q.strength || q.life || q.stream || q.counters;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 2;
}
