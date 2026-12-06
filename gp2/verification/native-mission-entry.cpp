// Compile against the same libwoj-mission.a as the player. Every argument
// is an existing, privately imported playable mission asset directory.
#include "session.hpp"
#include <iostream>
using namespace woj::mission;

int main(int argc,char** argv) {
    if(argc<2 || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    for(int i=1;i<argc;++i) {
        const std::filesystem::path dir=argv[i];
        auto world=load_world(dir/"world.bin");
        MissionAudio audio(dir/"audio");
        auto deploy=[&](bool opening) {
            return Session(world,dir,audio,false,{},100000,woj::display::TrafficDensity::high,1,opening);
        };
        auto direct=deploy(false);
        if(direct.scenario.entry!=Scenario::Entry::none || direct.scenario.scriptedView())return 3;
        auto live=deploy(true);
        if(live.scenario.source_clock() || live.scenario.entry!=Scenario::Entry::prepared ||
           live.simulation_identity()==direct.simulation_identity())return 4;
        if(!live.compatible_demo(direct.simulation_identity()) || !direct.compatible_demo(live.simulation_identity()) ||
           live.compatible_demo("other mission"))return 9;
        live.field(0);
        const bool tracking=bool(live.scenario.scriptedView());
        if(!tracking && (!live.panel.external || live.flight.view_mode!=1))return 5;
        int cockpit=-1,normal=-1;
        for(int field=2;field<1000;++field) {
            live.field(0);
            if(cockpit<0 && !live.scenario.scriptedView() && !live.panel.external)cockpit=live.scenario.source_clock();
            if(live.scenario.entry==Scenario::Entry::none) {normal=live.scenario.source_clock();break;}
        }
        if(cockpit<=0 || normal<10500 || normal<cockpit)return 6;
        int tutorial=-1;
        const bool queued=std::any_of(live.scenario.messages.begin(),live.scenario.messages.end(),
                                      [](const auto& m){return m.training;});
        if(queued) {
            if(live.panel.screen!=Screen::flight)return 16;
            for(int field=0;field<80 && live.panel.screen==Screen::flight;++field)live.field(1);
            if(live.panel.screen!=Screen::training)return 17;
            tutorial=live.scenario.source_clock();
            if(tutorial-live.scenario.entry_letterbox_open<1000 ||
               tutorial-live.scenario.entry_letterbox_open>1021)return 18;
            live.field(1);
            if(live.panel.screen!=Screen::training)return 19;
            live.field(0);live.field(1);
            if(live.panel.screen!=Screen::flight)return 20;
        }
        std::cout<<live.mission_title()<<" | "<<(tracking?"tracking":"chase")
                 <<" | cockpit "<<cockpit<<" | normal "<<normal<<" | queued tutorial "<<tutorial<<std::endl;
        live.restart();
        live.field(1);
        for(int field=0;field<100;++field)live.field(1);
        if(live.scenario.entry==Scenario::Entry::none)return 7;
        const auto original_entry=live.simulation_identity();
        auto shots=live.flight.statistic_shots;
        live.field(2);
        if(live.scenario.entry!=Scenario::Entry::none || live.scenario.scriptedView() ||
           live.panel.external || live.flight.statistic_shots!=shots)return 8;
        // Replay each entry from a known origin and feed identical fields.
        live.select_demo_entry(direct.simulation_identity());live.restart();
        if(live.scenario.entry!=Scenario::Entry::none)return 10;
        for(int field=0;field<70;++field){live.field(128);direct.field(128);}
        if(live.scenario.source_clock()!=direct.scenario.source_clock() ||
           live.flight.yaw!=direct.flight.yaw || live.flight.position.x!=direct.flight.position.x ||
           live.scenario.fired!=direct.scenario.fired)return 12;
        live.select_demo_entry(original_entry);live.restart();
        if(live.scenario.entry!=Scenario::Entry::prepared)return 11;
        auto twin=deploy(true);
        for(int field=0;field<1000 && live.scenario.entry!=Scenario::Entry::none;++field) {
            live.field(1|128);twin.field(1|64);
            if(twin.scenario.entry!=live.scenario.entry)return 13;
            if(live.scenario.entry!=Scenario::Entry::none &&
               (live.flight.yaw!=twin.flight.yaw || live.flight.position.x!=twin.flight.position.x))return 14;
        }
        // On the very first permitted field, then every field until response,
        // steer in opposite directions with the same forward thrust.
        bool steered=false;
        for(int field=0;field<40 && !steered;++field) {
            live.field(1|128);twin.field(1|64);
            steered=std::abs(live.flight.yaw-twin.flight.yaw)>.001;
        }
        if(!steered)return 15;
    }
    SDL_Quit();
}
