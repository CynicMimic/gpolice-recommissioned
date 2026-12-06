#include "mission_files.hpp"
#include "collision.hpp"
#include "world.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char** argv) {
    if(argc<2 || argc>4)return 2;
    auto files=load_mission_files(argv[1]);auto profiles=files.profiles;profiles[1414]=profiles.at(1421);profiles[1408]=profiles.at(1421);
    auto tables=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");
    RoadMap::Region region;region.width=region.height=32;region.cells.resize(32*32);
    for(auto& cell:region.cells)cell.lower={2,0,0};
    tables.roads.regions={region};tables.roads.lanes[2].fill(1);tables.road_clearance[3038]=600;
    CollisionData collision;FlightWorld world;world.retail=&collision;world.ground_height=[](double,double){return 0.;};
    auto require=[](bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);};
    for(bool straight:{false,true}) {
        tables.roads.lanes[2].fill(straight?1:2);
        Scenario::Bytes script(4096);
        auto w=[&](int at,int value){for(int k=0;k<4;++k)script.at(at+k)=unsigned(value)>>(8*k);};
        constexpr int count=6,objects=32,events=800,table=864;
        auto obj=[](int id){return objects+80*id;};
        script[0]=count;script[4]=3;w(8,objects);w(12,table);w(16,table);
        for(int i=0;i<count;++i) {
            int at=obj(i);w(at,i+1<count?obj(i+1):0);w(at+4,(i==2||i==3)?-2:i==4?-1:i);
            if(i==4) {w(at+8,1);w(at+12,obj(1));continue;}
            if(i==2||i==3) {w(at+12,100352);w(at+16,600);w(at+20,i==2?100352:130000);continue;}
            script[at+9]=i?4:1;w(at+12,3038);w(at+28,i==5?200000:100000);w(at+32,600);w(at+36,100000);w(at+64,i==5?133:i?139:1);
        }
        int cursor=900;
        auto event=[&](int index,int test,const std::vector<int>& params,const std::vector<std::vector<int>>& actions) {
            int at=events+16*index;w(table+index*4,at);script[at]=index;script[at+2]=test;script[at+3]=actions.size();
            w(at+4,cursor);for(int v:params){w(cursor,v);cursor+=4;}
            w(at+8,cursor);int refs=cursor;cursor+=actions.size()*4;
            for(std::size_t i=0;i<actions.size();++i){w(refs+4*i,cursor);for(int v:actions[i]){w(cursor,v);cursor+=4;}}
        };
        event(0,0,{},{{5,obj(0)}});
        event(1,0,{},{{5,obj(1)},{5,obj(5)},{4,obj(1),obj(3)},{22,obj(1),obj(2)},{30,obj(1),obj(2)},
                      {22,obj(5),obj(5)},{48,obj(5),obj(5)},{0,events+32}});
        event(2,25,{obj(4),0},{{4,obj(1),obj(3)}});
        Scenario game(script,files.objectives,profiles,&world);game.setSteeringTables(tables);
        require(game.actors[1].order==4 && game.actors[1].target==3 && game.actors[1].ground_target==2,"OnRoad overwrote combat order");
        require(game.actors[5].order==48 && game.actors[5].ground_mode==22 && game.actors[5].ground_target==5,"GoCrazy overwrote OffRoad");
        require(game.actors[5].turret_initialized && game.actors[5].next_turret_clock>=1025 &&
                game.actors[5].next_turret_clock<=1594,"paired turret constructor schedule");
        game.civilians.slots.resize(1);auto& civilian=game.civilians.slots[0];
        civilian.road.active=true;civilian.road.position={210000,600,100000};civilian.road.bucket_position=civilian.road.position;
        game.actors[5].next_turret_clock=1;
        // This synthetic case begins with an already stopped ground controller.
        game.actors[5].steering.active=true;game.actors[5].steering.motion.requested=0;
        game.actors[5].steering.position={200000,600,100000};
        game.tick(.02,{},&world);
        const bool fired=std::find(game.fired.begin(),game.fired.end(),2)!=game.fired.end();
        require(fired==straight,"movement condition must follow straight-lane handoff");
        require(game.actors[5].velocity.x==0 && game.actors[5].velocity.z==0,"authored self-target GoCrazy moved");
        require(game.actors[5].opportunistic_target==AmbientTraffic::first_id && game.actors[5].paired_turret.burst==2,
                "GoCrazy did not acquire traffic and advance turret firing");
        require(std::any_of(game.rounds().begin(),game.rounds().end(),[](const auto& shot) {
            return shot.weapon==FlightWeapon::laser && shot.type==10 && shot.damage==200 && shot.actor_half_y==200;
        }),"paired turret did not emit its original laser type");
        if(straight)require(game.actors[1].ground_mode==0 && game.actors[1].steering.road.active,"OnRoad did not enter road controller");
        else require(game.actors[1].ground_mode==3 && game.actors[1].velocity.x==0 && game.actors[1].velocity.z==0 &&
                     game.actors[1].position.x==100000 && game.actors[1].position.z==100000,"nonstraight OnRoad did not stop");
    }
    if(argc>=3) {
        // Keep the shipped Story 2 object groups, condition25 and event71 action;
        // replace only setup and place one ground actor near its actual endpoint.
        auto original=load_mission_files(argv[2]);auto program=decode_program(original.script);
        auto& script=original.script;
        auto w=[&](int at,int value){for(int k=0;k<4;++k)script.at(at+k)=unsigned(value)>>(8*k);};
        const int events=mission_word(script,16),first=mission_word(script,events+4),second=mission_word(script,events+8);
        const int event71=mission_word(script,events+71*4);
        int cursor=(int(script.size())+3)&~3;script.resize(cursor+256);
        const std::vector<std::vector<int>> actions{{5,program.objects[57]},
            {30,program.objects[57],program.objects[88]},{0,event71}};
        script[first+2]=0;script[first+3]=actions.size();w(first+8,cursor);int refs=cursor;cursor+=actions.size()*4;
        for(int i=0;i<int(actions.size());++i){w(refs+4*i,cursor);for(int v:actions[i]){w(cursor,v);cursor+=4;}}
        script[second+2]=0;script[second+3]=0;
        auto data=load_world(std::filesystem::path(argv[2])/"world.bin");
        auto original_tables=load_steering_tables(std::filesystem::path(argv[2])/"steering.bin");
        FlightWorld actual;actual.retail=&data.collision;
        for(const auto& r:data.regions)actual.dome_domains.push_back(r.domain);
        actual.ground_height=[&](double x,double z){return data.regions[2].ground_at(x,z);};
        Scenario game(script,original.objectives,original.profiles,&actual);game.setSteeringTables(original_tables);
        game.actors[57].position=game.actors[88].position;game.actors[57].position.z-=2000;
        game.tick(.02,game.actors[game.player_id].position,&actual);
        require(std::find(game.fired.begin(),game.fired.end(),71)!=game.fired.end(),"authored Story2 condition25 did not fire");
        require(game.actors[57].ground_mode==0 && game.actors[57].order==4 && game.actors[57].target==89,
                "authored Story2 event71 did not resume convoy waypoint89");
        std::cout<<"Authored Story2 group111 condition25 and event71 waypoint89 handoff passed\n";
        // A second bounded setup exercises moving OffRoad on the real Story2 map.
        w(mission_word(script,refs+4),22);
        Scenario offroad(script,original.objectives,original.profiles,&actual);offroad.setSteeringTables(original_tables);
        offroad.actors[57].position=offroad.actors[88].position;offroad.actors[57].position.z-=60000;
        const auto from=offroad.actors[57].position;
        for(int field=0;field<100;++field)offroad.tick(.02,offroad.actors[offroad.player_id].position,&actual);
        const auto& moving=offroad.actors[57];
        require(moving.ground_motion_active && moving.ground_motion.speed>0 &&
                std::hypot(moving.position.x-from.x,moving.position.z-from.z)>1000,
                "authored Story2 APC did not use moving OffRoad controller");
        require(std::find(offroad.fired.begin(),offroad.fired.end(),71)==offroad.fired.end(),
                "OffRoad incorrectly fired OnRoad completion");
        std::cout<<"Authored Story2 APC moving OffRoad floor/obstacle integration passed (100 fields)\n";
    }
    if(argc==4) {
        auto original=load_mission_files(argv[3]);auto& script=original.script;
        auto w=[&](int at,int value){for(int k=0;k<4;++k)script.at(at+k)=unsigned(value)>>(8*k);};
        const int table=mission_word(script,16),first=mission_word(script,table+4),second=mission_word(script,table+8);
        const int event78=mission_word(script,table+78*4);
        script[first+2]=0;script[first+3]=script[event78+3];w(first+8,mission_word(script,event78+8));
        script[second+2]=0;script[second+3]=0;
        auto original_tables=load_steering_tables(std::filesystem::path(argv[3])/"steering.bin");
        auto data=load_world(std::filesystem::path(argv[3])/"world.bin");
        FlightWorld actual;actual.retail=&data.collision;
        for(const auto& r:data.regions)actual.dome_domains.push_back(r.domain);
        actual.ground_height=[&](double x,double z){return data.regions[0].ground_at(x,z);};
        Scenario game(script,original.objectives,original.profiles,&actual);game.setSteeringTables(original_tables);
        require(game.actors[65].steering.type==133 && game.actors[65].ground_mode==22 && game.actors[65].order==48,
                "authored Story10 event78 did not preserve OffRoad/GoCrazy");
        const auto start=game.actors[65].position;
        game.civilians.slots.resize(1);auto& road=game.civilians.slots[0].road;
        road.active=true;road.position={int(start.x)+10000,int(start.y),int(start.z)};road.bucket_position=road.position;
        bool laser=false;
        for(int field=0;field<90;++field) {
            game.tick(.02,game.actors[game.player_id].position,&actual);
            for(const auto& shot:game.rounds())laser|=shot.shooter==65 && shot.weapon==FlightWeapon::laser && shot.damage==200;
        }
        std::cout<<"Story10 ground origin "<<start.x<<","<<start.y<<","<<start.z<<" -> "<<game.actors[65].position.x<<","<<game.actors[65].position.y<<","<<game.actors[65].position.z<<" speed "<<game.actors[65].ground_motion.speed<<" grounded "<<game.actors[65].ground_motion.grounded<<"\n";
        require(laser,"authored Story10 turret did not emit laser");
        require(std::abs(game.actors[65].position.x-start.x)<2000 && std::abs(game.actors[65].position.z-start.z)<2000 &&
                game.actors[65].ground_motion.speed==0 && game.actors[65].ground_motion.grounded,
                "authored Story10 self-target droid failed to settle");
        std::cout<<"Authored Story10 event78 ground settling and GoCrazy child-turret laser passed\n";
    }
    std::cout<<"Ground mode preservation, self-target GoCrazy and straight-lane condition25 handoff passed\n";
}
