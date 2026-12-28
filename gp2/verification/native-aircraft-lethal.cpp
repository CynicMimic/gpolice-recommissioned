#include "aircraft_death.hpp"
#include "mission_files.hpp"
#include "world.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc==1){int role,type,space,state,ended,n=0;unsigned seed,expected;while(std::cin>>role>>type>>space>>seed>>state>>expected>>ended){bool falls=steering::aircraft_lethal_falls(role,type,space,seed);if(seed!=expected||state!=(falls?22:21)||ended!=!falls)throw std::runtime_error("Original lethal branch mismatch");++n;}std::cout<<"PASS "<<n<<" original state0 choices, RNG states and immediate/falling branches\n";return n?0:2;}
 auto files=load_mission_files(argv[1]);auto script=files.script;
 for(int i=1,n=mission_half(script,4),table=mission_word(script,16);i<n;++i){int at=mission_word(script,table+4*i);script[at+2]=script[at+3]=0;}
 auto t=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");auto data=load_world(std::filesystem::path(argv[1])/"world.bin");FlightWorld world;world.retail=&data.collision;world.math_tables=&t;world.ground_height=[&](double x,double z){return data.regions[0].ground_at(x,z);};for(auto&r:data.regions)world.dome_domains.push_back(r.domain);
 auto require=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
 for(int role:{15,14})for(bool fall:{false,true})for(int pending:{0,2,3,4,8}) {
  if(role==14&&!fall)continue;
  if(pending&&!fall)continue;
  Scenario s(script,files.objectives,files.profiles,&world);s.cinematic=true;s.setSteeringTables(t);for(auto&a:s.actors)a.active=false;
  auto&a=s.actors.at(21);require(aircraft_role(a,s.player_id)==15,"Requires Movie3 normal role15 aircraft21");
  if(role==14)a.steering.initial.family=3;
  a.active=true;a.destroyed=false;a.hull=a.max_hull;a.order=0;a.target=-1;a.position.y+=6000;
  auto&c=a.steering;c.active=true;c.motion=c.initial;c.motion.velocity={0,-100,0};c.position={int(a.position.x),int(a.position.y),int(a.position.z)};c.last_clock=0;c.next_callback=100;c.visible=true;c.orientation=steering::heading_matrix(t,0);
  if(role==15&&fall){c.state=8;c.visible=false;}
  // Offscreen landing uses the short callback interval until the
  // pending command is consumed. Other cases keep the standard flight setup.
  const bool landing=role==15 && fall;
  if(landing){c.state=8;c.visible=false;}
  unsigned seed=0;while(bool(((seed*12345u+1)&1023)>=300)!=fall)++seed;s.randomState()=seed;
  s.damage(a.id,a.hull+1,s.player_id);require(a.active&&!a.destroyed&&a.hull<0&&a.lethal_stage==1,"Lethal impact removed MOB before AI callback");
  if(role==15&&fall)require(c.state==8,"Lethal command reset landing state before callback");
  if(landing)require(c.state==8,"Lethal hit prematurely cleared landing state");
  for(int f=0;f<4;++f)s.tick(.02,{},&world);
  require(a.active&&!a.destroyed&&s.randomState()==seed,"Lethal choice consumed before deadline");
  s.tick(.02,{},&world);
  if(landing)require(c.next_callback==150,"Pending lethal command changed landing callback cadence");
  if(!fall){require(!a.active&&a.destroyed&&a.steering.state==21,"Immediate fatal branch did not finish");require(std::find(s.targetRegistry().begin(),s.targetRegistry().end(),a.id)==s.targetRegistry().end(),"Immediate death left registry link");continue;}
  if(role==15)require(c.next_callback==150,"Offscreen landing fatal callback lost original50-clock interval");
  c.visible=true;
  require(a.active&&!a.destroyed&&a.lethal_stage==2&&c.state==22&&!c.crash.active,"Falling choice skipped next callback initialization");
  require(std::find(s.targetRegistry().begin(),s.targetRegistry().end(),a.id)!=s.targetRegistry().end(),"Falling MOB was prematurely unregistered");
  while(s.source_clock()<166)s.tick(.02,{},&world);
  require(a.active&&!a.destroyed&&a.lethal_stage==3&&c.crash.active&&c.state==(role==14?26:27),"Next callback did not initialize wreck");
  const int death_until=a.death_until;
  if(pending) {
   // Emulate the pending order written by a later individual or group action.
   // The active lethal command must still own steering until terminal contact.
   a.order=pending;a.target=s.player_id;++a.order_generation;
   s.tick(.02,{},&world);
   require(a.active && a.lethal_stage==3 && c.crash.active && c.state==(role==14?26:27),
           "A new order interrupted a falling wreck");
  }
  int fields=0;while(a.active&&fields++<700)s.tick(.02,{},&world);
  require(!a.active&&a.destroyed&&fields<700,"Wreck did not finish at actual city contact");
  require(std::find(s.targetRegistry().begin(),s.targetRegistry().end(),a.id)==s.targetRegistry().end(),"Terminal contact left registry link");
  if(role==14)require(death_until==5100&&s.source_clock()>=unsigned(death_until)&&s.source_clock()<unsigned(death_until+21),"Role14 five-second finalization changed");
  std::cout<<"Controlled role "<<role<<" terminal clock "<<s.source_clock()<<" position "<<a.position.x<<' '<<a.position.y<<' '<<a.position.z<<'\n';
 }
 {Scenario s(script,files.objectives,files.profiles,&world);s.cinematic=true;s.setSteeringTables(t);for(auto&v:s.actors)v.active=false;
 auto&a=s.actors.at(21);a.active=true;a.hull=a.max_hull;a.order=0;a.target=-1;a.position.y=2400;
 auto&c=a.steering;c.active=true;c.motion=c.initial;c.motion.velocity={0,-1000,0};c.position={int(a.position.x),2400,int(a.position.z)};c.last_clock=0;c.next_callback=10000;c.visible=true;c.orientation=steering::heading_matrix(t,0);
 s.randomState()=777;s.damage(a.id,a.hull+1,s.player_id);int fields=0;while(a.active&&fields++<100)s.tick(.02,{},&world);
 require(!a.active&&a.destroyed&&c.state==21&&s.source_clock()<10000&&s.randomState()==777,"Negative-hull contact waited for AI deadline or consumed fatal-choice RNG");
 require(std::find(s.targetRegistry().begin(),s.targetRegistry().end(),a.id)==s.targetRegistry().end(),"Pre-deadline terminal contact left registry link");
 std::cout<<"PASS actual city contact before10000 AIdeadline at "<<s.source_clock()<<" with no fatal-choice draw\n";}
 world.space=true;Scenario orbital(script,files.objectives,files.profiles,&world);orbital.setSteeringTables(t);auto&ship=orbital.actors.at(21);ship.active=true;ship.hull=ship.max_hull;orbital.damage(21,ship.hull,orbital.player_id);require(!ship.active&&ship.destroyed&&!ship.lethal_stage,"Orbital immediate destruction changed");
 std::cout<<"PASS lethal impact/retained deadline, immediate removal, two-stage falling initialization, pending orders during fall, active registry and terminal city contact cleanup\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
