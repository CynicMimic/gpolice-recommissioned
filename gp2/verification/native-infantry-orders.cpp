#include "mission_files.hpp"
#include "world.hpp"
#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=2)return 2;
 auto files=load_mission_files(argv[1]);auto script=files.script;auto program=decode_program(script);
 const int table=mission_word(script,16),count=mission_half(script,4);
 for(int i=1;i<count;++i){int e=mission_word(script,table+i*4);script[e+2]=0;script[e+3]=0;}
 auto tables=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");auto data=load_world(std::filesystem::path(argv[1])/"world.bin");
 FlightWorld world;world.retail=&data.collision;world.ground_height=[&](double x,double z){return data.regions[0].ground_at(x,z);};for(auto& r:data.regions)world.dome_domains.push_back(r.domain);
 Scenario game(script,files.objectives,files.profiles,&world);game.cinematic=true;game.setSteeringTables(tables);
 for(auto& a:game.actors)a.active=false;
 auto& infantry=game.actors.at(88);auto& target=game.actors.at(18);
 if(infantry.model!=3933 || target.steering.type!=220)throw std::runtime_error("requires PAL Story14");
 infantry.active=true;infantry.hull=infantry.max_hull;infantry.order=4;infantry.target=18;
 target.active=true;target.hull=target.max_hull;target.target=-1;target.position=infantry.position;target.position.z+=100000;
 const auto start=infantry.position;std::set<int> phases;bool jumped=false;
 for(int f=0;f<300;++f){game.tick(.02,{},&world);phases.insert(infantry.infantry.phase);jumped|=infantry.infantry.jumping;}
 const double displacement=std::hypot(infantry.position.x-start.x,infantry.position.z-start.z);
 if(!infantry.ground_motion_active || infantry.steering.road.active || !jumped || displacement<1000)throw std::runtime_error("infantry native motion/jump dispatch missing");
 if(phases.size()<2)throw std::runtime_error("infantry animation did not advance");
 std::cout<<"Story14 power suit88: displacement="<<displacement<<" phases=";for(int p:phases)std::cout<<p<<',';std::cout<<" grounded="<<infantry.ground_motion.grounded<<'\n';
 // A stationary authored suit turns/fires through its root muzzle and runs
 // the source burst/rest controller; a nearby target is kept in the same view.
 infantry.order=2;target.position=infantry.position;target.position.z+=12000;target.position.y=infantry.position.y+1000;
 // Keep this controlled gun target stationary: its earlier road controller
 // otherwise ignores a presentation-position edit and resumes its old route.
 target.actor_class=0;target.steering.active=false;target.steering.road={};target.velocity={};
 int shots=0;
 for(int f=0;f<250;++f){game.tick(.02,{},&world);for(const auto& r:game.rounds())if(r.shooter==88 && r.age_clock<=21){++shots;}}
 if(!shots)throw std::runtime_error("power suit never emitted its authored cannon");
 std::cout<<"Story14 power suit88: shots="<<shots<<" recovery="<<infantry.infantry.recovery<<'\n';
 // Original ScoutBike binding is also available to production Scenario.
 if(!tables.mounts.count({target.hierarchy,0}) || !tables.mounts.count({target.hierarchy,1}))throw std::runtime_error("ScoutBike hierarchy mount import missing");
 std::cout<<"ScoutBike220 HRC8203 has both source muzzle bindings\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
