// Same-ID pilot loss with an Appear action inside the loss listener.
// Use retail-pilot-replacement.py and the fighter removal mission imports.
#include "mission_files.hpp"
#include "world.hpp"

#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>

namespace woj::mission {
struct ScenarioProbe {
    bool replies=false;
    int personal=0;
    int early=0,late=0,gate=0,order=0,activation=0;
    int failures() const {return personal+early+late+gate+order+activation;}

    void test(const MissionFiles& files,const FlightWorld& world,bool inactive,int id,int peer,
              int due,bool damage,bool old,bool companion,int assign,int post,
              int state,int saved,int delivered,int reply,bool pending) {
        Scenario s(files.script,files.objectives,files.profiles,&world);
        for(auto& t:s.triggers)t.armed=false;
        s.fired.clear();
        auto& a=s.actors.at(id);
        auto& c=a.steering;
        s.action_clock_=due-1000;
        if(!a.active)s.action({5,{id}});
        if(!s.actors.at(peer).active)s.action({5,{peer}});
        if(!a.active || !s.actors[peer].active || !s.pilot_orders(a))
            throw std::runtime_error("Expected a pair of city pilots");
        a.arn_collision=false;
        s.prepare_aircraft(a,world);
        c.next_callback=due;c.last_clock=due-250;
        c.chosen=c.reference=a.target=peer;
        c.command=a.order=2;
        a.orders={6,6,false};
        if(!damage) {
            c.gate_course=true;
            c.state=28;
            c.gate_return_state=18;
        }
        const int team=int(s.objects.size()),other=team+(assign==2);
        s.objects.push_back({-5,0,-1,-1,false,{}});
        s.objects.push_back({-5,0,-1,-1,false,{}});
        if(companion)s.action({41,{other,peer}});
        if(old)s.action({41,{team,id}});
        auto roster=[&](const Scenario& copy,int joined) {
            if(copy.objects[id].team!=joined)return false;
            for(int group:{team,team+1}) {
                std::vector<int> expected;
                if(group==joined)expected.push_back(id);
                if(companion && group==other)expected.push_back(peer);
                if(copy.objects[group].members!=expected)return false;
            }
            return true;
        };
        if(!roster(s,old?team:-1))throw std::runtime_error("Unexpected initial roster");
        if(replies) {
            s.attacked(s.player_id,id);
            // These B05 pilots oppose the player. The S13 pilots are allies.
            if(s.aggressors[id].empty()!=inactive)++personal;
        }
        const int event=int(s.triggers.size());
        s.triggers.push_back({inactive?19u:10u,{id,0},{}});
        auto& actions=s.triggers.back().actions;
        if(post==1)actions.push_back({2,{id,peer}});
        actions.push_back({5,{id}});
        if(post==2)actions.push_back({2,{id,peer}});
        if(post==3)actions.push_back({39,{s.player_id,id}});
        if(assign)actions.push_back({41,{other,id}});
        s.activate(event);
        // Probe just the loss notification on a copy. Action 41 can put a
        // fresh link back before the retiring pilot releases its slot.
        auto copy=s;
        copy.action_clock_=due;
        auto& retiring=copy.actors[id];
        retiring.destroyed=true;
        retiring.active=false;
        copy.unregisterActor(retiring);
        if(copy.fired!=std::vector<int>{event} || !roster(copy,assign?other:-1))++early;

        s.action_clock_.reset();
        s.fields_=std::uint64_t(due-1)*50/1040;
        if(damage)s.damage(id,a.hull+401);
        else s.action({7,{id}});
        if(!a.active || !s.fired.empty())throw std::runtime_error("Premature loss");
        s.steer_aircraft(a,world,due,true);
        const auto& list=s.targetRegistry();
        if(s.fired!=std::vector<int>{event} || !a.active || a.destroyed ||
           std::count(list.begin(),list.end(),id)!=1 || c.activation_clock!=due ||
           c.next_callback<=due || c.next_callback>due+200 || (c.next_callback-due)%50)++activation;
        if(!roster(s,-1))++late;
        if(replies && (!s.aggressors[id].empty() || !copy.aggressors[id].empty()))++personal;
        if(c.gate_course || c.gate_return_state!=saved || c.state!=state)++gate;
        if(a.orders.delivered!=delivered || a.orders.acknowledged!=reply || a.orders.pending!=pending ||
           a.order!=(pending?2:0) || a.target!=(pending?peer:-1) || c.reference!=-1 || c.chosen!=-1)++order;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    const bool replies=argc==4 && std::string(argv[3])=="--replies";
    if(argc!=3 && !replies)throw std::runtime_error("Expected program directory and B13 import");
    const auto tables=load_steering_tables(std::filesystem::path(argv[2])/"steering.bin");
    FlightWorld world;
    world.math_tables=&tables;
    CollisionData collision;
    world.retail=&collision;
    ScenarioProbe probe;
    probe.replies=replies;
    std::set<std::tuple<std::string,int,bool,bool,bool,int,int>> seen;
    for(int i=0;i<(replies?576:432);++i) {
        std::string key;
        int id,peer,due,assign,post,next,state,saved,delivered,reply;
        bool damage,old,companion,pending;
        if(!(std::cin>>key>>id>>peer>>due>>damage>>old>>companion>>assign>>post>>next>>state>>saved
                     >>delivered>>reply>>pending) ||
           (key!="story-13" && key!="bonus-05") || id==peer || due<1000 || due>1000000 ||
           assign<0 || assign>2 || post<0 || post>(replies?3:2) || next<=due || next>due+200 || (next-due)%50 ||
           !seen.emplace(key,id,damage,old,companion,assign,post).second)
            throw std::runtime_error("Invalid PAL row");
        const auto files=load_mission_files(std::filesystem::path(argv[1])/key);
        int before=probe.failures();
        probe.test(files,world,key=="story-13",id,peer,due,damage,old,companion,assign,post,
                   state,saved,delivered,reply,pending);
        if(!before && probe.failures())std::cerr<<"First difference "<<key<<" "<<id<<" "<<damage
            <<" "<<old<<" "<<companion<<" "<<assign<<" "<<post<<"\n";
    }
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Extra PAL data");
    if(replies)std::cout<<probe.personal<<" personal ";
    std::cout<<seen.size()<<" replacements "<<probe.early<<" listener "<<probe.late<<" final "<<probe.gate
             <<" gate "<<probe.order<<" order "<<probe.activation<<" activation\n";
    return probe.failures()?1:0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<"\n";
    return 2;
}
