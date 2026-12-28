// PAL type 10 is delivered on removal. A rearm waits for another destruction.
#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

namespace woj::mission {
struct ScenarioProbe {
    static void check(Scenario& s,int id,int size,int selector) {
        auto& event=s.triggers.at(id);
        const auto victims=s.members(event.args.at(0));
        if(event.test!=10 || event.args.at(1)!=selector || int(victims.size())!=size)
            throw std::runtime_error("Unexpected Destroyed declaration");
        // Keep the real group and substitute just a self-rearm. No flight
        // or other event can supply the loss in this controlled check.
        for(auto& t:s.triggers)t.armed=false;
        for(auto& a:s.actors)a.active=false;
        for(int n:victims) {
            auto& a=s.actors.at(n);
            a.active=true;a.destroyed=false;a.lethal_stage=a.death_until=0;
            a.hull=a.max_hull=100;
        }
        s.fired.clear();
        event.actions={{0,{id}}};
        s.activate(id);
        for(int n:victims) {
            const auto before=s.fired.size();
            s.damage(n,1000,s.player_id);
            if(!s.actors[n].destroyed || !event.armed || s.fired.size()!=before+1 || s.fired.back()!=id)
                throw std::runtime_error("Missing removal notification at event "+std::to_string(id));
            s.damage(n,1000,s.player_id);
            s.tick(.02,{});
            if(s.fired.size()!=before+1)throw std::runtime_error("Counted one loss twice");
        }
        // A plain deletion delivers no Destroyed event. A scripted kill does.
        auto& subject=s.actors.at(victims[0]);
        subject.active=true;subject.destroyed=false;
        s.action({6,{subject.id}},nullptr);
        if(s.fired.size()!=victims.size())throw std::runtime_error("Deletion counted as destruction");
        subject.active=true;
        s.action({7,{subject.id}},nullptr);
        if(s.fired.size()!=victims.size())throw std::runtime_error("Kill delivered inside action list");
        s.tick(.02,{});
        if(s.fired.size()!=victims.size()+1)throw std::runtime_error("Scripted destruction missed");
        subject.active=true;subject.destroyed=false;
        s.action({7,{subject.id}},nullptr);
        s.action({1,{id}},nullptr);
        s.tick(.02,{});
        s.activate(id);
        s.tick(.02,{});
        if(s.fired.size()!=victims.size()+1)throw std::runtime_error("Cancelled Kill replayed");

        // The custom player still evaluates authored Any/All on a field.
        s.custom_required=0;
        event.actions.clear();
        s.fired.clear();
        for(int n:victims) {
            auto& a=s.actors.at(n);
            a.active=true;a.destroyed=false;a.hull=100;
        }
        for(int n:victims) {
            s.damage(n,1000,s.player_id);
            if(s.fired.size()!=std::size_t(!selector && n!=victims.front()))
                throw std::runtime_error("Custom rule ran inside retail callback");
            s.tick(.02,{});
            if(s.fired.size()!=std::size_t(!selector || n==victims.back()))
                throw std::runtime_error("Custom Any/All timing changed");
        }
    }
};
}

int main(int argc,char** argv) try {
    if(argc!=7)throw std::runtime_error("Usage: woj-destroyed-events-check S30 S13 B05 S23 S24 B10");
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    const auto check=[&](int arg,int id,int size,int selector) {
        const auto files=load_mission_files(argv[arg]);
        Scenario game(files.script,files.objectives,files.profiles,nullptr,false,nullptr,1,true);
        ScenarioProbe::check(game,id,size,selector);
    };
    check(1,14,13,0);
    check(2,35,5,0);
    check(3,9,3,0);
    check(3,11,3,0);
    check(4,20,6,1);
    check(5,30,21,1);
    check(6,27,6,1);
    const std::filesystem::path path=argv[1];
    auto world=load_world(path/"world.bin");
    MissionAudio audio(path/"audio");
    Session session(world,path,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
    session.set_civilian_collisions(false);
    for(int pass=0;pass<2;++pass) {
        if(pass)session.restart();
        const auto& g=session.scenario;
        // The PAL neutral run first loses members at 39712 and 51260.
        // The former 37440 endpoint fell before both. Check each field
        // through both removals, including the earlier endpoint.
        int destroyed=0;
        for(int field=1;field<=2600;++field) {
            session.field(0);
            destroyed=0;
            for(int id=28;id<=40;++id)destroyed+=g.actors.at(id).destroyed;
            if(std::count(g.fired.begin(),g.fired.end(),14)!=destroyed)
                throw std::runtime_error("S30 event 14 must count each destroyed group member once");
            if(field==1800 && destroyed)throw std::runtime_error("S30 loss before the PAL window");
        }
        if(destroyed!=2)throw std::runtime_error("S30 expected two group losses");
        std::cout<<"S30 at "<<g.source_clock()<<" counted "<<destroyed<<" losses\n";
    }
    std::cout<<"PASS 57 group members, both operands, deletion, scripted kill, custom Any/All and S30 restart\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
