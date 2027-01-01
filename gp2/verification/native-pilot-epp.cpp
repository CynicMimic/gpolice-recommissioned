// Compare live city pilot contact handling up to and beyond EPP disable.
#include "session.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace woj::mission {
struct ScenarioProbe {
    int cases=0,hits=0,disables=0,health=0,charge=0,order=0,team=0,timing=0,random=0;
    struct State {
        int hp,resistance,posted,accepted,disabled,joined,motion;
        unsigned seed;
        void read() {
            if(!(std::cin>>hp>>resistance>>posted>>accepted>>disabled>>joined>>motion>>seed))
                throw std::runtime_error("Short EPP contact");
        }
    };
    int failures() const {return health+charge+order+team+timing+random;}

    void check(Scenario s) {
        int id,player,visible,due,count;
        State first;
        std::cin>>id>>player>>visible>>due;
        first.read();
        if(!(std::cin>>count) || count<3 || count>40 || first.disabled)
            throw std::runtime_error("Bad EPP sequence");
        for(auto& e:s.triggers)e.armed=false;
        s.entry=Scenario::Entry::cockpit;
        s.returnPlayerView();
        s.action_clock_=93000;
        auto& a=s.actors.at(id);
        if(!a.active)s.action({5,{id}});
        if(!s.pilot_orders(a) || !a.active || s.world_->space || s.scriptedCamera() ||
           s.objects[id].team!=-1 || first.hp>a.max_hull)
            throw std::runtime_error("Expected an ordinary city pilot");
        s.prepare_aircraft(a,*s.world_);
        auto& c=a.steering;
        c.visible=visible;
        c.next_callback=due;
        c.state=first.motion;
        a.hull=first.hp;
        a.epp_resistance=first.resistance;
        a.orders={first.posted,first.accepted,false};
        const int group=int(s.objects.size());
        s.objects.push_back({-5,0,-1,-1,false,{}});
        if(first.joined)s.action({41,{group,id}});
        if(s.objects[id].team!=(first.joined?group:-1))
            throw std::runtime_error("Missing pilot team");
        s.steering_random_=first.seed;
        ++cases;
        bool reported=false;
        for(int step=0;step<count;++step) {
            State row;
            int draws;
            row.read();
            if(!(std::cin>>draws) || (draws!=0 && draws!=12))
                throw std::runtime_error("Bad EPP draw count");
            const int prior=failures();
            const auto when=due-40+step;
            s.action_clock_=when;
            s.clock=double(when)/1040;
            // A nonplayer aircraft hit does not deliver another attack
            // notification. Only the source class matters on this path.
            s.damage(id,1,player?s.player_id:id,true);
            ++hits;
            disables+=draws==12;
            health+=a.hull!=row.hp;
            charge+=a.epp_resistance!=row.resistance;
            order+=a.orders.delivered!=row.posted || a.orders.acknowledged!=row.accepted ||
                   a.disabled!=bool(row.disabled) || bool(s.objects[id].flags&16)!=bool(row.disabled);
            team+=s.objects[id].team!=(row.joined?group:-1);
            timing+=c.state!=row.motion || c.next_callback!=due || !a.active;
            random+=s.steering_random_!=row.seed;
            if(!reported && failures()!=prior) {
                std::cerr<<"pilot "<<id<<" player "<<player<<" shown "<<visible<<" team "<<first.joined
                         <<" step "<<step<<" resistance "<<row.resistance<<"/"<<a.epp_resistance
                         <<" seed "<<row.seed<<"/"<<s.steering_random_<<"\n";
                reported=true;
            }
        }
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
    std::string kind;
    while(std::cin>>kind) {
        if(kind!="epp")throw std::runtime_error("Unexpected contact series");
        q.check(session.scenario);
    }
    std::cout<<q.cases<<" cases, "<<q.hits<<" hits, "<<q.disables<<" initial disables. Mismatches on hull "
             <<q.health<<", resistance "<<q.charge<<", orders "<<q.order<<", team "<<q.team
             <<", timing "<<q.timing<<", random "<<q.random<<"\n";
    return q.cases && !q.failures()?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
