// Compare the player light scales, exhaust gate and generator after each
// GAMEGYRO engine pass. Inputs come from verify-gyro-calls.py --rows.
#include "flight.hpp"
#include "player_jets.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace woj::mission;
namespace {
void check(bool ok,const std::string& label) {
    if(!ok)throw std::runtime_error(label);
}

// Only the first seed and the observed controller clocks are supplied.
// No caller state resets between the chase and the first civilian wake.
void chase(std::istringstream& row) {
    bool venom;
    unsigned seed,expected,now=0,previous=0;
    std::string tag;
    check(bool(row>>tag>>venom>>seed>>expected) && tag=="chase","invalid chase header");
    GyroHover hover;
    while(!(row>>std::ws).eof()) {
        check(bool(row>>now) && now>previous && now<10000,"invalid chase clock");
        previous=now;
        GyroPass pass{now};
        hover.update(now<4000?750:0,0,now,0,0,false,seed,&pass);
        pass.finish(seed,1,false,venom);
    }
    check(previous>=4000 && seed==expected,"wrong first civilian seed");
}

void replay(const char* name) {
    std::ifstream input(name);
    std::string line;
    unsigned count=0,chases=0;
    while(std::getline(input,line)) {
        std::istringstream row(line);
        if(line.compare(0,6,"chase ")==0) {chase(row);++chases;continue;}
        const std::string label="gyro engine row "+std::to_string(++count);
        unsigned clock,mask,seed,after;
        int view,mode,throttle,draws;
        bool venom;
        std::array<int,2> glow;
        check(bool(row>>clock>>view>>mode>>throttle>>venom>>mask>>seed
                      >>glow[0]>>glow[1]>>draws>>after) && (row>>std::ws).eof(),label+" malformed");
        GyroPass pass{clock};
        PlayerJets::Engine engine;
        engine.boost=mode==2 || mode==3 || mode==5 || mode==6;
        engine.drive=throttle;
        engine.middle=venom;
        pass.finish(seed,view,engine.boost,venom,mask);
        check(seed==after && pass.glow==glow && (pass.exhaust?(venom?10:8):0)==draws,label);
        PlayerJets jets;
        jets.step(clock,engine,false,{},&pass);
        check(jets.glow==glow && jets.pod.count==unsigned(draws>0) &&
              jets.middle.count==unsigned(draws>0 && venom) && seed==after,label+" render state");
    }
    check(input.eof() && count,"missing or empty engine input");
    std::cout<<count<<" PAL engine passes and "<<chases<<" chase sequences matched\n";
}
}

int main(int argc,char** argv) try {
    unsigned seed=0;
    GyroPass pass{2000};
    pass.finish(seed,1,false,false,2);
    check(!pass.exhaust && seed==1 && pass.glow[0]==0 && pass.glow[1]==65,"single lamp at threshold");
    pass.clock=2001;
    pass.finish(seed,2,true,true,0);
    check(!pass.exhaust && seed==1 && pass.glow==std::array<int,2>{},"dark cockpit");
    pass.finish(seed,5,true,true,0);
    check(pass.exhaust && seed!=1,"external after threshold");
    // The two glow draws precede renewal on the first neutral update.
    Flight player;
    player.spawn({0,50000,0},0);
    player.set_vehicle(3038);
    FlightWorld world;
    seed=1733744490u;
    pass.clock=10062;
    player.step(.02,{},world,&pass);
    check(pass.renewal && seed==1733744490u,"renewal deferred until traffic");
    steering::next_random(seed);
    steering::next_random(seed);
    const auto* cycle=pass.renewal;
    pass.finish(seed,player.view_mode,player.gyro_boosted(),false);
    check(cycle->period==2021 && cycle->strength==29 && !pass.renewal,"post-traffic selection");
    check(seed==2044940888u && pass.glow==std::array<int,2>{69,78} &&
          !pass.exhaust && player.velocity.y==0,"tracked deployment ordering");
    for(int i=1;i<argc;++i)replay(argv[i]);
    std::cout<<"gyro engine checks passed\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
