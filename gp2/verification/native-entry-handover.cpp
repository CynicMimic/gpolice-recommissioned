// Late tracking release and subsequent mode 2 dispatch. See docs/PS1-AUDIT.md.
#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

static void require(bool ok,const char* what) {
    if(!ok)throw std::runtime_error(what);
}

static void check(const std::filesystem::path& path,int release,int prior_calls) {
    auto world=load_world(path/"world.bin");
    MissionAudio audio(path/"audio");
    Session s(world,path,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
    s.set_civilian_collisions(false);
    auto& g=s.scenario;
    const auto calls=[&](int id){return std::count(g.fired.begin(),g.fired.end(),id);};
    for(int i=0;i<1000 && !calls(release);++i)s.field(0);
    require(calls(release)==1 && calls(2)==prior_calls,"Unexpected scripted activation");
    const auto cut=g.source_clock();
    s.field(0);
    require(g.entry==Scenario::Entry::cockpit && calls(2)==prior_calls,"Skipped player pass");
    auto restore=s.capture_flight();
    const auto start=g.source_clock(),seed=g.randomState();
    s.field(8);
    for(int i=0;i<80;++i)s.field(0);
    require(s.panel.screen==Screen::pause && g.source_clock()==start &&
            g.randomState()==seed && calls(2)==prior_calls,"Pause advanced entry");
    s.field(8);
    const auto finish=[&] {
        s.field(0);
        require(calls(2)==prior_calls && g.entry==Scenario::Entry::cockpit,"Early mode 2");
        s.field(0);
        require(calls(2)==prior_calls+1 && g.entry==Scenario::Entry::none,"Missing mode 2");
        return g.randomState();
    };
    const auto after=finish();
    std::cout<<s.mission_title()<<" cut "<<cut<<" player "<<start<<" normal "<<g.source_clock()
             <<" activations "<<calls(2)<<'\n';
    restore();
    require(finish()==after,"Resume diverged");
    restore();
    const auto shots=s.flight.statistic_shots;
    s.field(2);
    require(g.entry==Scenario::Entry::none && calls(2)==prior_calls+1 &&
            s.flight.statistic_shots==shots,"Skip failed during cockpit wait");
    for(int i=0;i<4;++i)s.field(0);
    require(calls(2)==prior_calls+1,"Repeated mode 2 after skip");
    restore();
    s.restart();
    s.field(0);
    require(g.entry==Scenario::Entry::tracking && !calls(2),"Restart retained entry state");
}

int main(int argc,char** argv) try {
    require(argc==5,"Usage: woj-entry-handover-check S02 S07 S17 S28");
    require(SDL_Init(SDL_INIT_AUDIO)==0,SDL_GetError());
    check(argv[1],5,0);
    check(argv[2],96,0);
    check(argv[3],6,0);
    check(argv[4],11,1); // Event 11 itself activates 2 before returning control.
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
