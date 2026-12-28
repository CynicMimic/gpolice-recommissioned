// SCES-01625, first automatically queued training panel. See docs/PS1-AUDIT.md.
#include "session.hpp"
#include "debug_tools.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;

static void require(bool ok,const char* what) {
    if(!ok)throw std::runtime_error(what);
}

static void run(const std::filesystem::path& path,bool orbital,double extent) {
    auto data=load_world(path/"world.bin");
    MissionAudio audio(path/"audio");
    Session session(data,path,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
    session.set_civilian_collisions(false);
    session.set_presentation_extent(extent);
    auto& panel=session.panel;
    auto& scenario=session.scenario;
    for(int i=0;i<900 && panel.screen==Screen::flight;++i)session.field(0);
    require(panel.screen==Screen::training && !panel.tutorial_ready(),"training never opened");
    const auto initial=session.capture_flight();
    const auto start=scenario.source_clock();
    const auto seed=scenario.randomState();
    const unsigned series[]={192955194u,192955194u,4112515062u,4112515062u,3338957615u,3338957615u,648213196u};
    if(orbital)require(seed==636772635,"unexpected pre-panel state");
    // Reproduce both sides of the edge, then confirm the per-craft choice
    // survives the in-memory checkpoint without being applied on normal close.
    for(unsigned pad:{1u,512u}) {
        initial();
        for(int age=1;age<=60;++age) {
            session.field(age<47?0:pad);
            require(panel.screen==Screen::training,"early or held input dismissed training");
            require(panel.tutorial_ready()==(age>=49),"menu deadline");
            require(scenario.source_clock()==start,"flight advanced during training");
            require(scenario.randomState()==(orbital?series[std::min(age,7)-1]:seed),"training random stream");
        }
        session.field(0);session.field(pad);
        require(panel.screen==Screen::flight && scenario.source_clock()==start,"fresh press or paused clock");
        const auto resume=session.capture_flight();
        for(int pass=0;pass<2;++pass) {
            if(pass)resume();
            scenario.messages.push_back({0,0,0,-1,true,"Follow-up"});
            session.field(0);
            require((panel.screen==Screen::training)==(pad==1),"subsequent training selection");
        }
    }
    initial();
    for(int i=0;i<48;++i)session.field(0);
    PlayerInput dismiss;dismiss.restart=true;
    session.field(dismiss);
    require(panel.screen==Screen::flight,"live menu choice");
    session.restart();
    for(int i=0;i<900 && panel.screen==Screen::flight;++i)session.field(0);
    require(panel.screen==Screen::training && !panel.tutorial_ready(),"skip leaked into new flight");
    std::cout<<"PASS "<<session.mission_title()<<" training at "<<start<<" extent "<<extent<<'\n';
}

int main(int argc,char** argv) try {
    require(argc==6,"usage: woj-training-check STORY_1 STORY_2 STORY_6 STORY_14 STORY_25");
    require(SDL_Init(SDL_INIT_AUDIO)==0,"audio");
    for(int i=1;i<=5;++i)run(argv[i],i==5,1);
    run(argv[5],true,4./3);
    woj::debug::Demo journal;
    journal.entries.resize(2);journal.clip_end=2;
    journal.entries.back().skip_training=true;
    journal.entries.back().in.hover_down=true;
    std::string error;
    const auto parsed=woj::debug::parse_demo(woj::debug::demo_text(journal),error);
    require(parsed && !parsed->entries.front().skip_training && parsed->entries.back().skip_training &&
            parsed->entries.back().in.hover_down,"journal action flags");
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
