#include "mission_files.hpp"
#include "collision.hpp"
#include "steering.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    auto files=load_mission_files(argv[1]);
    auto profiles=files.profiles;
    auto base=profiles.at(1421);
    auto put=[](Scenario::Bytes& b,int at,int value) {
        for(int k=0;k<4;++k)b.at(at+k)=unsigned(value)>>(8*k);
    };
    put(base,0,0);put(base,120,1);profiles[1276]=base;
    put(base,0,1);profiles[1277]=base;
    put(base,120,5);profiles[1278]=base;
    Scenario::Bytes script(4096);
    auto w=[&](int at,int value){put(script,at,value);};
    constexpr int count=7,objects=32,events=800,table=864;
    script[0]=count;script[4]=3;w(8,objects);w(12,table);w(16,table);
    for(int i=0;i<count;++i) {
        int at=objects+80*i;w(at,i+1<count?at+80:0);w(at+4,i==5?-5:i);
        if(i==5)continue;
        script[at+9]=1;w(at+12,3038);w(at+64,i==6?3:i==4?2:1);
    }
    int cursor=900;
    auto event=[&](int index,const std::vector<std::vector<int>>& actions) {
        int at=events+16*index;w(table+index*4,at);script[at]=index;script[at+3]=actions.size();w(at+4,0);
        w(at+8,cursor);int refs=cursor;cursor+=actions.size()*4;
        for(std::size_t i=0;i<actions.size();++i) {
            w(refs+4*i,cursor);
            for(int v:actions[i]) {w(cursor,v);cursor+=4;}
        }
    };
    auto obj=[](int id){return objects+80*id;};
    event(0,{{5,obj(0)}});
    event(1,{{5,obj(1)},{5,obj(2)},{5,obj(3)},{5,obj(4)},
        {41,obj(5),obj(1)},{41,obj(5),obj(2)},{41,obj(5),obj(3)},
        {49,obj(5),obj(0)},{39,obj(4),obj(0)}});
    event(2,{});
    Scenario game(script,files.objectives,profiles);
    auto tables=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");game.setSteeringTables(tables);
    game.tick(.02,{});
    auto require=[](bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);};
    require(game.actors[3].defender_leader==3 && game.actors[3].order==2 && game.actors[3].target==4,"interceptor assignment");
    require(game.actors[2].defender_leader==3 && game.actors[2].order==3 && game.actors[2].target==3,"wing formation assignment");
    game.actors[4].active=false;game.tick(.02,{});
    for(int i:{2,3})require(game.actors[i].defender_leader==-1 && game.actors[i].order==3 && game.actors[i].target==1,"flight rejoin");
    std::cout<<"TeamDefend script dispatch, interceptor allocation, wing formation and target-loss rejoin passed\n";
    event(1,{{5,obj(1)},{5,obj(2)},{5,obj(3)},{5,obj(4)},{5,obj(6)},
        {41,obj(5),obj(1)},{41,obj(5),obj(2)},{41,obj(5),obj(3)},
        {39,obj(6),obj(1)},{2,obj(5),obj(4)}});
    Scenario attacking(script,files.objectives,profiles);attacking.setSteeringTables(tables);
    attacking.tick(.02,{});
    require(attacking.actors[1].order==2 && attacking.actors[1].target==4,"team Attack leader order");
    for(int id:{2,3})require(attacking.actors[id].order==3 && attacking.actors[id].target==1 &&
        attacking.actors[id].defender_leader==1,"team Attack priority did not reinforce leader before stronger incidental threat");
    std::cout<<"TeamAttack leader/wing dispatch and priority10 over stronger incidental threat passed\n";
    FlightWorld domes;
    domes.dome_domains={{{0,0,0},{400000,100000,400000}},{{100000,0,0},{500000,100000,400000}}};
    Scenario crossing(script,files.objectives,profiles,&domes);crossing.setSteeringTables(tables);
    for(int id:{1,2,3})crossing.actors[id].position={260000,10000,200000};
    crossing.actors[4].position={280000,10000,200000};crossing.actors[6].active=false;
    crossing.tick(.02,{},&domes);
    for(int id:{2,3})require(crossing.actors[id].defender_leader<0,"team intercepted threat in another inner dome");
    crossing.actors[4].position={265000,10000,200000};crossing.tick(.02,{},&domes);
    for(int id:{2,3})require(crossing.actors[id].defender_leader==1,"team did not intercept threat after entering its dome");
    std::cout<<"Team threat inner-dome filter and entry recheck passed\n";

    // Ordinary Patrol uses the escorted actor's own list. The initial entry
    // predates the order. Refresh it at 1000 clocks, then lose the attacker.
    event(1,{{5,obj(1)},{5,obj(4)},{39,obj(4),obj(0)},{3,obj(1),obj(0)},{0,events+32}});
    event(2,{{39,obj(4),obj(0)}});
    script[events+34]=1;w(events+36,cursor);w(cursor,1);
    CollisionData empty;
    FlightWorld orbit;orbit.space=true;orbit.retail=&empty;orbit.math_tables=&tables;
    Scenario patrol(script,files.objectives,profiles,&orbit);
    auto& escort=patrol.actors[1];
    const auto& c=escort.steering;
    patrol.tick(.90,{},&orbit);
    require(c.command==3 && c.chosen==0,"Patrol reacted to an old threat");
    patrol.tick(.90,{},&orbit);
    require(escort.order==3 && escort.target==0 && c.command==2 && c.chosen==4,
            "Patrol ignored a new PutInAList or lost its original order");
    patrol.actors[4].active=false;
    patrol.tick(.90,{},&orbit);
    require(c.command==3 && c.chosen==0,"Patrol failed to return after interception");
    std::cout<<"Patrol threat-age check, PutInAList interception and rejoin passed\n";

}
