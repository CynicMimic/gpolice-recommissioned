// Compare the player's attached row-16 gun, civilian queue and first pilots.
#include "session.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

static void check(const std::filesystem::path& path,bool rhino,int yaw_rate,int pitch_rate,
                  std::initializer_list<std::pair<int,int>> pilots) {
    auto world=load_world(path/"world.bin");
    MissionAudio audio(path/"audio");
    Session s(world,path,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
    s.set_civilian_collisions(false);
    auto require=[&](bool ok,const char* part) {
        if(!ok)throw std::runtime_error(s.mission_title()+" failed "+part);
    };
    for(int run=0;run<2;++run) {
        if(run)s.restart();
        auto& g=s.scenario;
        const auto& gun=g.actors.at(g.player_id).ground_turret[0];
        require(gun.initialized==rhino && gun.next==(rhino?526:0),"gun creation");
        require(g.civilians.slots.size()==19,"civilian count");
        unsigned seed=rhino?1:0;
        for(const auto& slot:g.civilians.slots) {
            seed=seed*12345u+1;
            require(slot.wake==4500+int(seed&32767)%1000,"dormant deadline");
        }
        require(g.randomState()==seed,"seed before event 1");
        s.field(0);
        for(auto [id,due]:pilots)require(g.actors.at(id).steering.next_callback==due,"pilot deadline");
        if(!rhino)continue;
        for(int due=526;due<=3776;due+=250) {
            for(int i=0;i<32 && g.source_clock()<unsigned(due);++i)s.field(0);
            require(gun.last==due && gun.next==due+250,"period");
            const int age=due-526;
            require(gun.search_delay==(age==3250?3000:3000-age),"search delay");
            // Some mission effects still consume a different sequence. Only
            // compare angles where the first search has matching inputs.
            if(pitch_rate && age<3250)
                require(gun.yaw_rate==yaw_rate && gun.pitch_rate==pitch_rate &&
                        gun.yaw==std::int16_t(age*yaw_rate) && gun.pitch==-15000+age*pitch_rate,
                        "idle rotation");
        }
    }
    std::cout<<"PASS "<<s.mission_title()<<" creation and restart\n";
}

int main(int argc,char** argv) try {
    if(argc!=7)throw std::runtime_error("Usage: woj-rhino-start-check S21 B02 B06 B10 S02 S07");
    if(SDL_Init(SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    check(argv[1],true,-30,2,{{78,150}});
    check(argv[2],true,0,0,{{23,50},{22,150}});
    check(argv[3],true,8,3,{});
    check(argv[4],true,-46,3,{{37,50},{23,50},{36,150},{5,150},{24,150}});
    check(argv[5],false,0,0,{{7,100},{8,200}});
    check(argv[6],false,0,0,{{64,200},{65,100},{66,200}});
    SDL_Quit();
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
