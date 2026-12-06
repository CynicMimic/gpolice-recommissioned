#include "mission_files.hpp"
#include "world.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=2)return 2;auto files=load_mission_files(argv[1]);
 auto tables=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");
 auto worlddata=load_world(std::filesystem::path(argv[1])/"world.bin");
 FlightWorld world;world.retail=&worlddata.collision;world.ground_height=[&](double x,double z){return worlddata.regions[0].ground_at(x,z);};
 for(const auto& region:worlddata.regions)world.dome_domains.push_back(region.domain);
 auto script=files.script;const auto word=[&](int at,int value){for(int i=0;i<4;++i)script[at+i]=unsigned(value)>>(8*i);};
 // Retain original Movie1 placements, profile and collision map; isolate NPC21.
 const int eventtable=mission_word(script,16),events=mission_word(script,4);
 for(int i=1;i<events;++i){const int e=mission_word(script,eventtable+4*i);script[e+2]=0;script[e+3]=0;}
 const auto authored=decode_program(script);int group=-1;
 for(std::size_t i=0;i<authored.objects.size();++i) {
   const int at=authored.objects[i];
   if(mission_word(script,at+4)==-1 && mission_word(script,at+8)>=2) {
     group=int(i);word(at+8,2);word(at+12,authored.objects.at(18));word(at+16,authored.objects.at(19));break;
   }
 }
 if(group<0)throw std::runtime_error("Movie1 group fixture missing");
 Scenario game(script,files.objectives,files.profiles,&world);game.cinematic=true;game.setSteeringTables(tables);
 for(auto& actor:game.actors)actor.active=false;
 auto& actor=game.actors.at(21);actor.active=true;actor.hull=actor.max_hull;actor.order=0;actor.target=-1;
 const auto spawn=actor.position;
 for(int field=0;field<110;++field)game.tick(.02,{},&world);
 if(actor.position.y>=spawn.y-3000 || std::abs(actor.position.x-spawn.x)>1 || std::abs(actor.position.z-spawn.z)>1)
   throw std::runtime_error("idle NPC did not fall vertically and settle");
 std::cout<<"Movie1 NPC21 idle "<<spawn.y<<" -> "<<actor.position.y<<" mode "<<actor.npc_raptor.mode<<"\n";
 // Targeted movement and attack use an isolated empty collision region; query-level
 // avoidance and gun callbacks are separately checked against original fixtures.
 CollisionData empty;FlightWorld clear;clear.retail=&empty;clear.ground_height=[](double,double){return 0.;};
 int target=0;const auto program=decode_program(script);for(std::size_t i=0;i<program.objects.size();++i)if(mission_word(script,program.objects[i]+4)==-2){target=int(i);break;}auto& waypoint=game.actors.at(target);waypoint.position=actor.position;waypoint.position.z+=60000;
 auto& foe=game.actors.at(18);foe.active=true;foe.hull=foe.max_hull=1000000;foe.position=actor.position;foe.position.z+=60000;
 actor.order=4;actor.target=target;const auto start=actor.position;
 for(int field=0;field<100;++field)game.tick(.02,{},&clear);
 if(std::hypot(actor.position.x-start.x,actor.position.z-start.z)<500)throw std::runtime_error("NPC MoveTo did not walk");
 actor.order=2;actor.target=18;foe.position=actor.position;foe.position.z+=30000;foe.order=0;foe.target=-1;
 actor.npc_raptor.heading=0;actor.steering.orientation=steering::heading_matrix(tables,0);actor.guns.ready_at=0;
 bool fired=false;
 for(int field=0;field<100;++field){game.tick(.02,{},&clear);for(const auto& round:game.rounds())fired|=round.shooter==21 && round.type==1;}
 if(!fired)throw std::runtime_error("NPC attack did not emit authored type1 cannon");
 std::cout<<"Movie1 NPC21 bounded MoveTo and authored cannon emission passed\n";
 actor.order=4;actor.target=group;game.actors[18].active=true;game.actors[19].active=false;
 for(int field=0;field<2;++field)game.tick(.02,{},&clear);
 if(actor.steering.chosen!=18)throw std::runtime_error("NPC group did not choose active member");
 game.actors[18].active=false;game.actors[19].active=true;
 for(int field=0;field<2;++field)game.tick(.02,{},&clear);
 if(actor.steering.chosen!=19)throw std::runtime_error("NPC group did not rebind after member removal");
 actor.order=4;actor.target=target;waypoint.position=actor.position;waypoint.position.z+=100000;
 actor.npc_raptor.heading=0;actor.steering.orientation=steering::heading_matrix(tables,0);
 actor.npc_raptor_navigation.collision_region=0;
 CollisionGate gate{};gate.source=0;gate.destination=1;gate.width=1;gate.yaw=0;
 gate.position={actor.steering.position[0],actor.steering.position[1]-10240,actor.steering.position[2]-229376};
 empty.gates.push_back(gate);
 for(int field=0;field<2;++field)game.tick(.02,{},&clear);
 if(actor.npc_raptor_navigation.collision_region!=0)throw std::runtime_error("NPC crossed a closed corridor");
 empty.gates[0].open=true;
 for(int field=0;field<2;++field)game.tick(.02,{},&clear);
 if(actor.npc_raptor_navigation.collision_region!=1)throw std::runtime_error("NPC failed open corridor handoff");
 std::cout<<"NPC group rebind and closed/open corridor handoff passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
