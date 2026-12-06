#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

namespace {
void check(bool value,const char* why) {
    if(!value)throw std::runtime_error(why);
}
bool fired(const Session& s,int event) {
    const auto& seen=s.scenario.fired;
    return std::find(seen.begin(),seen.end(),event)!=seen.end();
}
int fragments(const Session& s) {
    return std::count_if(s.panel.asteroids->begin(),s.panel.asteroids->end(),[](const auto& a){return a.fragment;});
}
void neutral(Session& s,int count=1) {
    for(int i=0;i<count;++i) {
        check(s.panel.screen==Screen::flight,"premature end of flight");
        s.field(0);
    }
}
void wait_removed(Session& s,int id,int max_fields) {
    for(int n=0;n<max_fields && s.scenario.actors.at(id).active;++n)neutral(s);
    const auto& a=s.scenario.actors.at(id);
    check(a.destroyed && !a.active,"asteroid never completed its death");
    const auto& registry=s.scenario.targetRegistry();
    check(std::find(registry.begin(),registry.end(),id)==registry.end(),"dead target registered");
}
void parent(const MissionActor& a) {
    const int lo=a.steering.type==238?220:620;
    check(a.drawable_scale>=lo && a.drawable_scale<lo+32,"parent scale");
    check(a.asteroid_tint==0xc64f || a.asteroid_tint==0xb5ab || a.asteroid_tint==0xbded,"parent tint");
    check(a.max_hull==52*a.drawable_scale && a.collision_half.x==a.drawable_scale*208,"parent size and health");
}
void burst(const Session& s) {
    check(std::any_of(s.panel.effects.begin(),s.panel.effects.end(),
          [](const auto& e){return e.model==4957;}),"missing asteroid burst");
}
void story27(const std::filesystem::path& dir,const WorldData& w,MissionAudio& audio) {
    Session s(w,dir,audio,false);
    constexpr int ids[]={5,20,21,22,36,37,38,39,40,41};
    constexpr int scales[]={251,237,223,241,227,245,231,249,235,221};
    for(int n=0;n<10;++n) {
        const auto& initial=s.scenario.actors.at(ids[n]);
        check(initial.drawable_scale==scales[n],"original Story27 construction order");
    }
    const auto& actor=s.scenario.actors.at(5);
    parent(actor);
    const int first_scale=actor.drawable_scale,first_tint=actor.asteroid_tint;
    wait_removed(s,5,4000);
    check(fired(s,6),"neutral route missed proximity event 6");
    burst(s);
    const auto count=fragments(s);
    check(count==2 || count==3,"ordinary asteroid fragment count");
    for(const auto& f:*s.panel.asteroids)if(f.fragment) {
        check(f.tint==first_tint && w.models.count(f.model) && f.health>0,"child inheritance and model");
    }
    std::cout<<"Story27 neutral event6 field "<<s.fields<<" fragments "<<count<<" scale "<<first_scale<<" tint "<<first_tint<<'\n';
    s.field(8);const auto effects=s.panel.effects.size();s.field(0);
    check(s.panel.effects.size()==effects && fragments(s)==count,"pause advanced asteroid death");
    s.field(0,true);
    check(!fragments(s) && s.panel.effects.empty() && s.scenario.actors[5].active &&
          s.scenario.actors[5].drawable_scale==first_scale,"restart did not restore the encounter");
    neutral(s,2);
    auto& rock=s.scenario.actors.at(5);
    s.scenario.damage(5,rock.hull-1);check(rock.hull==1 && rock.active,"nonlethal damage");
    s.scenario.damage(5,1);s.scenario.damage(5,99999);
    wait_removed(s,5,150);burst(s);
    check(fragments(s)>=2 && fragments(s)<=3,"lethal hit repeated or lost");
    std::cout<<"Story27 damage actor5 field "<<s.fields<<" fragments "<<fragments(s)<<'\n';

    Session boss(w,dir,audio,false);
    // Event41 requires all 22 group78 members inactive. Supply that one
    // precondition to exercise the authored Appear, MoveTo and hull event.
    for(int wave=0;wave<2 && !fired(boss,41);++wave) {
        for(int id:{43,44,45,46,47,48,49,50,51,52,53,54,5,20,21,22,36,37,38,39,40,41})
            boss.scenario.actors.at(id).active=false;
        neutral(boss);
    }
    auto& b=boss.scenario.actors.at(55);
    check(fired(boss,41) && b.active,"large asteroid did not appear");parent(b);
    boss.scenario.damage(55,b.hull-999);
    wait_removed(boss,55,160);burst(boss);
    check(fired(boss,44) && !fragments(boss),"large asteroid incorrectly requested physical fragments");
    for(int id:{56,57,58})check(boss.scenario.actors.at(id).active,"missing mission-scripted successor");
    std::cout<<"Story27 events41/44 actor55 field "<<boss.fields<<" fragments 0, mission actors 56/57/58 active\n";
}
void story28(const std::filesystem::path& dir,const WorldData& w,MissionAudio& audio) {
    Session s(w,dir,audio,false);
    // The platform failure event constructs and destroys both rocks in its
    // own action list and repeats after two seconds.
    for(int id:{37,38,39,40})s.scenario.actors.at(id).active=false;
    for(int tick=0;tick<80 && !fired(s,16);++tick)neutral(s);
    check(fired(s,16),"platform failure event");
    wait_removed(s,90,100);wait_removed(s,92,100);
    parent(s.scenario.actors[90]);parent(s.scenario.actors[92]);burst(s);
    check(fragments(s)>=4 && fragments(s)<=6,"simultaneous asteroid death");
    std::cout<<"Story28 event16 actors90/92 field "<<s.fields<<" fragments "<<fragments(s)<<'\n';
    for(int i=0;i<160 && !fired(s,17);++i)neutral(s);
    check(fired(s,17),"platform repetition");
    wait_removed(s,90,100);wait_removed(s,92,100);
    check(fragments(s)<=10,"fragment budget exceeded");
    std::cout<<"Story28 repeat event17 field "<<s.fields<<" fragments "<<fragments(s)<<'\n';
    while(s.panel.screen==Screen::flight && s.fields<2400)neutral(s);
    const auto& sc=s.scenario;
    const int elapsed=int(sc.source_clock())-sc.failure_scene_clock;
    check(s.panel.screen==Screen::result && sc.result==MissionResult::failure,"missing failure result");
    check(sc.failure_scene_clock%250==0 && sc.failure_scene_clock>=sc.failure_request_clock && elapsed>=15000 && elapsed<15021,"failure scene duration");
    check(sc.cinematic_fade_clock<0,"movie fade on an ordinary failure");
    std::cout<<"Story28 failure request "<<sc.failure_request_clock<<" scene "<<sc.failure_scene_clock
             <<" result "<<sc.source_clock()<<'\n';
}
}
int main(int argc,char** argv)try {
    if(argc!=3)return 2;
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    for(int n=1;n<3;++n) {
        std::filesystem::path dir=argv[n];const auto w=load_world(dir/"world.bin");
        for(int id:{4359,4368,4369,4372,4901,4972})check(w.models.count(id),"missing orbital model");
        for(int id=4881;id<=4900;++id)check(w.models.count(id),"missing alternate fire frame");
        MissionAudio audio(dir/"audio");
        if(n==1)story27(dir,w,audio);else story28(dir,w,audio);
    }
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
