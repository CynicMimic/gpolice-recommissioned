// Supply the rows from retail-supply-waves.py and an S20 mission import.
#include "mission_files.hpp"
#include "world.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    struct Hit { int clock,id,amount,blast,hp; };
    static constexpr std::array<int,5> ids{46,45,47,44,73};
    static constexpr std::array<int,5> turns{118563,121913,125163,137263,140563};
    static constexpr std::array<int,4> second{45,46,47,73};
    static void require(bool ok,const char* message) {
        if(!ok)throw std::runtime_error(message);
    }
    static bool test(const MissionFiles& files,const SteeringTables& tables,const FlightWorld& world,
                     const std::array<Hit,72>& hits,const std::array<int,4>& order) {
        Scenario s(files.script,files.objectives,files.profiles,&world);
        s.setSteeringTables(tables);
        s.fired.clear();
        s.steering_random_=3938010596u;
        s.action_clock_=98363;
        s.fire(18);
        s.action_clock_.reset();
        auto count=[&](int id) {
            const auto& list=s.targetRegistry();
            return std::count(list.begin(),list.end(),id);
        };
        for(int i:ids) {
            auto& a=s.actors.at(i);
            const int due=(i==45 || i==47)?98413:98513;
            require(a.active && a.steering.activation_clock==98363 && a.steering.next_callback==due &&
                    count(i)==1,"Unexpected E18 group");
            s.prepare_aircraft(a,world);
        }
        require(s.steering_random_==2741326214u && s.triggers.at(21).armed,"Unexpected E18 draws or subscriber");
        // Supply the five retained deadlines. Other AI and scene updates do
        // not run here. E21 and E22 use the original S20 action lists.
        size_t cursor=0;
        for(size_t j=0;j<ids.size();++j) {
            const int id=ids[j],due=turns[j];
            auto& a=s.actors.at(id);
            a.steering.next_callback=due;
            a.steering.last_clock=due-250;
            while(cursor<hits.size() && hits[cursor].clock<due) {
                const auto& row=hits[cursor++];
                require(row.id==id && row.clock>98363 && row.amount>0 && row.amount<=1000 &&
                        (row.blast==0 || row.blast==1),"Unexpected contact order");
                if(a.hull>=-400 && row.hp < -400)a.steering.state=id==47 || id==73?10:9;
                s.fields_=(std::uint64_t(row.clock)*50+1039)/1040;
                s.action_clock_=row.clock;
                s.damage(id,row.amount,s.player_id,false,row.blast!=0);
                s.action_clock_.reset();
                if(!a.active || a.hull!=row.hp || count(id)!=1 || a.steering.next_callback!=due ||
                   (row.hp < -400 && a.steering.state!=21) || s.fired!=std::vector<int>{18})return false;
            }
            if(j==4)s.steering_random_=3886348452u;
            s.steer_aircraft(a,world,due,true);
            if(j<4 && (a.active || count(id) || s.fired!=std::vector<int>{18}))return false;
        }
        if(cursor!=hits.size() || s.fired!=std::vector<int>{18,21} || !s.triggers.at(22).armed ||
           s.steering_random_!=1956289484u || count(44))return false;
        for(int i:second) {
            auto& a=s.actors.at(i);
            if(!a.active || count(i)!=1 || a.steering.activation_clock!=140563 ||
               a.steering.next_callback!=((i==45 || i==47)?140713:140613))return false;
            s.prepare_aircraft(a,world);
        }
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{10000},{}});
        s.triggers.at(22).actions.push_back({0,{timer}});
        int due=150000;
        for(int id:order) {
            auto& a=s.actors.at(id);
            a.steering.next_callback=due;
            a.steering.last_clock=due-250;
            s.action_clock_=due-6;
            s.damage(id,a.hull+401,s.player_id,false,true);
            s.action_clock_.reset();
            if(!a.active || count(id)!=1 || s.fired.size()!=2)return false;
            s.steer_aircraft(a,world,due,true);
            if(a.active || count(id) || s.fired.size()!=size_t(2+(due==150750)))return false;
            due+=250;
        }
        return s.fired==std::vector<int>{18,21,22} && s.triggers.at(27).armed &&
               s.triggers[timer].armed && s.triggers[timer].due==160750;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)throw std::runtime_error("Expected an S20 import");
    const auto files=load_mission_files(argv[1]);
    const auto tables=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");
    FlightWorld world;
    world.math_tables=&tables;
    std::array<ScenarioProbe::Hit,72> hits{};
    int previous=0;
    for(auto& h:hits) {
        if(!(std::cin>>h.clock>>h.id>>h.amount>>h.blast>>h.hp) || h.clock<previous || h.clock>=140563)
            throw std::runtime_error("Invalid PAL contact");
        previous=h.clock;
    }
    auto order=ScenarioProbe::second;
    int failed=0;
    do {
        int v;
        for(int i:order)if(!(std::cin>>v) || v!=i)throw std::runtime_error("Invalid second wave order");
        if(!(std::cin>>v) || v!=150750)throw std::runtime_error("Invalid PAL deadline");
        if(!ScenarioProbe::test(files,tables,world,hits,order))++failed;
    } while(std::next_permutation(order.begin(),order.end()));
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Extra PAL rows");
    std::cout<<"24 S20 wave orders, "<<failed<<" differences\n";
    return failed?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
