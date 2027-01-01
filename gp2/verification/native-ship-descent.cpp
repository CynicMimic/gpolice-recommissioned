// Supply the controlled S12 states to the actual Scenario and its three pilots.
#include "session.hpp"
#include <array>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
using Hits=std::array<std::array<int,4>,159>;
struct ScenarioProbe {
    static void replay(Scenario s,int trial,const Hits& hits) {
        int owner,reverse,turns;
        unsigned seed;
        std::array<int,3> due{};
        std::cin>>owner>>reverse>>seed>>due[0]>>due[1]>>due[2]>>turns;
        if(!std::cin || owner<0 || owner>=3 || turns<1 || turns>=260)
            throw std::runtime_error("Bad PAL history");
        int turn=-1;
        auto require=[&](bool pass,const char* what) {
            if(!pass)throw std::runtime_error(std::string(what)+" at history "+
                std::to_string(trial)+", turn "+std::to_string(turn));
        };
        for(int i=0;i<3;++i) {
            auto& a=s.actors.at(52+i);
            require(a.active && a.ship_section() && a.hull==10000,"ship placement");
            s.prepare_aircraft(a,*s.world_);
            auto& c=a.steering;
            c.last_clock=59508;
            c.next_callback=due[i];
            c.visible=false;
        }
        // Preserve the recorded gun order and clocks, changing only which
        // of the three linked sections receives this fixture's impacts.
        for(int i=0;i<159;++i) {
            const auto [when,amount,shooter,hull]=hits[i];
            s.fields_=(when*5+103)/104;
            s.clock=s.fields_*.02;
            require(int(s.source_clock())==when && hull==10000-63*i && amount==63,"impact");
            s.damage(52+owner,amount,shooter);
            for(int part=0;part<3;++part)
                require(s.actors[52+part].hull==10000-63*(i+1),"shared damage");
        }
        s.randomState()=seed;
        for(turn=0;turn<turns;++turn) {
            int when,part,shown,next,timer,draws;
            unsigned expected;
            std::cin>>when>>part>>shown>>next>>timer>>expected>>draws;
            require(bool(std::cin),"truncated pilot");
            int due_part=-1;
            for(int k=0;k<3;++k) {
                int i=reverse?2-k:k;
                if(s.actors[52+i].active && (due_part<0 ||
                   s.actors[52+i].steering.next_callback<s.actors[52+due_part].steering.next_callback))due_part=i;
            }
            require(due_part>=0 && due_part==part,"dispatch order");
            auto& a=s.actors[52+part];
            auto& c=a.steering;
            require(c.next_callback==when,"incoming clock");
            c.visible=shown;
            s.fields_=(when*5+103)/104;
            s.clock=s.fields_*.02;
            s.steer_aircraft(a,*s.world_,when,true);
            require((a.active?c.next_callback:0)==next,"outgoing clock");
            require(s.randomState()==expected,"random state");
            for(int i=0;i<3;++i) {
                int state,hull,posted,ack,registered,vy;
                std::cin>>state>>hull>>posted>>ack>>registered>>vy;
                auto& observed=s.actors[52+i];
                require(bool(std::cin),"truncated observation");
                require(observed.active==bool(registered) && observed.destroyed!=bool(registered),"lifetime");
                require(observed.hull==hull,"hull");
                if(registered) {
                    const bool lethal=observed.sinking.owner==observed.steering.type-233 ||
                        observed.sinking.state==21;
                    require(lethal==(posted==1),"pending lethal order");
                }
                require(observed.steering.state==state,"state");
                require(observed.steering.motion.velocity[1]==vy,"velocity");
                if(observed.active)require(observed.sinking.timer==timer,"timer");
            }
        }
        for(int i=0;i<3;++i)require(!s.actors[52+i].active,"unreported loss");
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
    Hits hits{};
    for(auto& hit:hits)for(auto& value:hit)std::cin>>value;
    int cases=0;
    std::cin>>cases;
    if(cases!=126)return 2;
    for(int i=0;i<cases;++i)ScenarioProbe::replay(s.scenario,i,hits);
    if(!(std::cin>>std::ws).eof())return 2;
    std::cout<<"126 controlled S12 histories matched\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
