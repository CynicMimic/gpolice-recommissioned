// Forced-state check of the original success tail (docs/native-mission-scenario.md#success-tail--1-december-2026).
// Story 24, Escape attempt: deploy with neutral input, optionally record an
// enemy crossing (flag 1), then arm the authored success event E28 (a
// 12-second timer, normally armed by E27) and keep stepping with no input.
// Reports when E31/E32 run, whether flag 33 (the bonus/Artwork 5 reward flag)
// and optional 17 are set, and on which field the result screen appears.
// Arming E28 skips the flight that normally leads to it: this measures the
// script/tail mechanism, not a playthrough. --fire runs the event at once.
//
// --replay PAD feeds a recorded digital-pad route headlessly through
// Session::field (as woj-story-pilot builds its Session), then finishes a
// pending success tail with no input like ./play --replay, and reports the
// result field, flag 33, objectives and the events fired after the pad.
//
// Usage: woj-success-tail-check ASSETS [--crossed] [--event N] [--fire]
//        woj-success-tail-check ASSETS --replay PAD [--briefing]
#include "session.hpp"

#include <SDL.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace woj::mission {
struct ScenarioProbe {
    static void fire(Scenario& s,int id){s.fire(id);}
    static void arm(Scenario& s,int id){s.activate(id);}
    static void flag(Scenario& s,int id,bool value){s.writeFlag(id,value);}
};
}
using namespace woj::mission;

int main(int argc,char** argv) {
    if(argc<2){std::cerr<<"Usage: woj-success-tail-check ASSETS [--crossed] [--event N] [--fire]\n";return 2;}
    const std::filesystem::path assets=argv[1];
    bool crossed=false,fire=false,briefing=false;int event=28;std::string pad;
    for(int i=2;i<argc;++i) {
        const std::string a=argv[i];
        if(a=="--crossed")crossed=true;
        else if(a=="--event")event=std::stoi(argv[++i]);
        else if(a=="--fire")fire=true;
        else if(a=="--replay")pad=argv[++i];
        else if(a=="--briefing")briefing=true;
        else {std::cerr<<"Unknown option "<<a<<"\n";return 2;}
    }
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_AUDIO)!=0){std::cerr<<SDL_GetError()<<"\n";return 1;}
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,pad.empty()||briefing,{},100000,woj::display::TrafficDensity::high,1);
    std::cout<<"mission "<<game.mission_title()<<"\n";
    if(!pad.empty()) {
        std::ifstream in(pad);if(!in){std::cerr<<"Cannot read "<<pad<<"\n";return 1;}
        for(std::string line;std::getline(in,line);) {
            line=line.substr(0,line.find('#'));std::istringstream row(line);std::string op;int n=0;unsigned mask=0;
            if(!(row>>op) || op!="run")continue;
            row>>n>>std::hex>>mask;
            for(int i=0;i<n;++i)game.field(mask&16383,mask&16384);
        }
        const unsigned end=game.fields;const auto events=game.scenario.fired.size();
        const int pad_result=int(game.scenario.result);
        if(game.scenario.result==MissionResult::flying && game.scenario.success_request_clock>=0)
            for(int i=0;i<3000 && game.scenario.result==MissionResult::flying;++i)game.field(0u);
        std::cout<<"pad end field "<<end<<" result "<<pad_result<<" | final field "<<game.fields<<" (+"<<game.fields-end<<")"
                 <<" result "<<int(game.scenario.result)<<" screen "<<int(game.panel.screen)<<" hull "<<game.flight.hull
                 <<" flag33 "<<game.scenario.flag(33)<<" events after pad";
        for(auto i=events;i<game.scenario.fired.size();++i)std::cout<<" "<<game.scenario.fired[i];
        std::cout<<" objectives";
        for(int i=0;i<32;++i)if(game.scenario.objective[i]!=ObjectiveState::hidden)std::cout<<" "<<i<<"="<<int(game.scenario.objective[i]);
        std::cout<<"\n";
        return 0;
    }
    // Deploy from the briefing and dismiss any tutorial panel with Cross taps.
    for(int i=0;i<4000 && game.panel.screen!=Screen::flight;++i)game.field(i%2?0u:1u);
    for(int i=0;i<200;++i)game.field(0u);
    if(game.panel.screen!=Screen::flight){std::cout<<"not in flight\n";return 1;}
    if(crossed)ScenarioProbe::flag(game.scenario,1,true);
    const unsigned start=game.fields;
    std::cout<<"flight field "<<start<<" flag1 "<<game.scenario.flag(1)<<" flag33 "<<game.scenario.flag(33)<<"\n";
    std::size_t seen=game.scenario.fired.size();
    if(fire)ScenarioProbe::fire(game.scenario,event);else ScenarioProbe::arm(game.scenario,event);
    std::cout<<(fire?"fired E":"armed E")<<event<<" at field "<<game.fields<<" result "<<int(game.scenario.result)<<"\n";
    int result_field=-1,last_screen=int(game.panel.screen),scene_field=-1;
    auto watch=[&] {
        while(seen<game.scenario.fired.size())
            std::cout<<"field "<<game.fields<<" (+"<<game.fields-start<<") event "<<game.scenario.fired[seen++]<<"\n";
        if(scene_field<0 && game.scenario.success_scene_clock>=0) {
            scene_field=int(game.fields);std::cout<<"field "<<game.fields<<" (+"<<game.fields-start<<") end state 4 begins\n";
        }
        if(int(game.panel.screen)!=last_screen) {
            last_screen=int(game.panel.screen);
            std::cout<<"field "<<game.fields<<" (+"<<game.fields-start<<") screen "<<last_screen<<"\n";
        }
    };
    watch();
    for(int i=0;i<6000 && game.scenario.result==MissionResult::flying;++i) {
        game.field(0u);watch();
        if(game.scenario.result!=MissionResult::flying)result_field=int(game.fields);
    }
    if(result_field<0 && game.scenario.result!=MissionResult::flying)result_field=int(game.fields);
    std::cout<<"result "<<int(game.scenario.result)<<" at field "<<result_field<<" (+"<<result_field-int(start)<<")"
             <<" flag33 "<<game.scenario.flag(33)<<" objective17 "<<int(game.scenario.objective[17])
             <<" hull "<<game.flight.hull<<"\n";
    return 0;
}
