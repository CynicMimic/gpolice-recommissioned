// Use the rows for one imported mission from retail-turret-window.py.
#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>

namespace woj::mission {
struct ScenarioProbe {
    int cases=0,steps=0,losses=0,life=0,strength=0,stream=0,registry=0,listener=0,wakes=0;
    void replay(Scenario s,int id,const std::string& mode,int hp,int due,unsigned seed,int delay) {
        for(auto& event:s.triggers)event.armed=false;
        s.fired.clear();
        auto& a=s.actors.at(id);
        if(a.actor_class!=5 || !s.world_ || !s.world_->retail)throw std::runtime_error("Expected retail turret");
        if(!a.active)s.action({5,{id}});
        a.steering.visible=false;
        auto& gun=a.ground_turret[0];
        s.initialize_ground_turrets(a,0);
        if(!a.active || !gun.initialized || a.hull!=hp)throw std::runtime_error("Unexpected initial turret "+std::to_string(id));
        gun.next=due;
        gun.search_delay=delay;
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{1000},{}});
        s.triggers.push_back({10,{id,0},{{0,{timer}}}});
        s.triggers.back().armed=true;
        s.steering_random_=seed;
        ++cases;
        for(char op:mode) {
            char code;
            int when,amount,alive,hull,dead,next,draws;
            unsigned end;
            if(!(std::cin>>code>>when>>amount>>alive>>hull>>dead>>next>>draws>>end) || code!=op)
                throw std::runtime_error("Malformed step");
            s.action_clock_=when;
            switch(op) {
            case 'K':case 'C':s.action({op=='K'?7u:6u,{id}});break;
            case 'H':case 'h':case 'B':case 'b':s.damage(id,amount,-1,false,op=='B' || op=='b');break;
            case 'D':if(a.active)s.steer_ground_turrets(a,*s.world_,when);break;
            default:throw std::runtime_error("Invalid operation");
            }
            ++steps;
            losses+=dead;
            life+=a.active!=bool(alive);
            strength+=alive && a.hull!=hull;
            const auto& ids=s.targetRegistry();
            registry+=std::count(ids.begin(),ids.end(),id)!=alive;
            listener+=dead?(s.fired.size()!=1 || s.fired[0]!=timer+1 || !s.triggers[timer].armed ||
                            s.triggers[timer].due!=unsigned(when+1000)):!s.fired.empty();
            stream+=s.steering_random_!=end;
            wakes+=alive && gun.next!=next;
        }
    }
    void test(Scenario s) {
        if(!s.world_)throw std::runtime_error("No world");
        auto world=*s.world_;
        world.effect_visible=[](Vec3,int,int){return false;};
        s.world_=&world;
        std::string mission,mode;
        int id,hp,due,delay;
        unsigned seed;
        while(std::cin>>mission) {
            if(!(std::cin>>id>>mode>>hp>>due>>seed>>delay))throw std::runtime_error("Malformed case");
            replay(s,id,mode,hp,due,seed,delay);
        }
        if(!cases || !std::cin.eof())throw std::runtime_error("Invalid input");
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
    std::cout<<q.cases<<" cases "<<q.steps<<" steps "<<q.losses<<" losses "<<q.life<<" life "
             <<q.strength<<" strength "<<q.registry<<" registry "<<q.listener<<" listener "
             <<q.stream<<" stream "<<q.wakes<<" wakes\n";
    return q.life || q.strength || q.registry || q.listener || q.stream || q.wakes;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 2;
}
