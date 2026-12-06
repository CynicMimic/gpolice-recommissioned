#include "flight.hpp"
#include "steering.hpp"
#include <iostream>
#include <map>
#include <stdexcept>
using namespace woj::mission;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
FlightProjectile shot(int type,Vec3 position,Vec3 velocity) {
    FlightProjectile p{FlightWeapon::epp,position,velocity,4000/1040.,-1};
    p.type=type;p.damage=type?2000:1;p.wall_half=100;return p;
}
int main(int argc,char**argv) {
    if(argc!=2)return 2;
    const auto tables=load_steering_tables(argv[1]);
    FlightWorld world;world.math_tables=&tables;
    world.targets={{10,{0,10000,0},100,true},{11,{0,10000,1000},100,true}};
    Flight f;f.spawn({50000,10000,0},0);f.projectiles.push_back(shot(1,{0,10000,-800},{0,0,81250}));
    f.step(.1,{},world);
    require(f.projectiles.size()==1 && f.projectiles[0].type==1,"Super EPP stopped at an actor");
    require(f.hits.size()==2 && f.hits[0].actor_id==10 && f.hits[1].actor_id==11,"Super EPP did not penetrate both targets once");
    require(f.emissions.size()==2 && f.emissions[0].type==1 && f.emissions[0].clock_offset==-12 &&
            f.emissions[1].clock_offset==-4,"EPP maintenance emissions lost their original50-clock timing");
    f.projectiles[0].position={0,10000,0};f.step(.02,{},world);
    require(f.hits.empty(),"Super EPP re-hit a permanently excluded actor");
    require(f.emissions.empty(),"EPP emission events survived a later public step");
    f.step(4,{},world);require(f.projectiles.empty(),"Penetrating EPP did not expire");
    world.targets.clear();world.floor=0;
    f.spawn({50000,10000,0},0);f.projectiles.push_back(shot(1,{0,500,0},{4000,-10000,8000}));
    f.step(.08,{},world);
    require(f.projectiles.size()==1 && f.projectiles[0].type>=10,"Super EPP did not survive the wall");
    require(f.projectiles[0].velocity.x<1100 && f.projectiles[0].velocity.z<2100,"First wall contact did not quarter tangent speed");
    f.step(.8,{},world);
    require(!f.blasts.empty(),"Super EPP did not create its periodic volume");
    bool pulse=false;for(const auto& impact:f.impacts)pulse|=impact.pulse;
    require(pulse,"Periodic volume did not expose a separate presentation event");
    f.step(4,{},world);require(f.projectiles.empty() && f.blasts.empty(),"Contact EPP or its volumes leaked past lifetime");
    f.spawn({50000,10000,0},0);f.projectiles.push_back(shot(0,{0,500,0},{0,-10000,0}));
    f.step(.08,{},world);require(f.projectiles.empty(),"Normal EPP survived its wall contact");
    world.floor=-1e12;world.targets={{10,{0,10000,0},100,true}};
    world.player_target={7,{0,10000,0},100,false};
    f.spawn({50000,10000,0},0);f.blasts.push_back({{0,10000,0},0,0,{}});
    f.step(.8,{},world);std::map<int,int> total,count;
    for(const auto& hit:f.hits){total[hit.actor_id]+=hit.damage;++count[hit.actor_id];}
    require(count[10]==3 && total[10]==1800,"Three volume stages did not each damage the target once");
    require(count[7]==3 && total[7]==1800,"Volume did not include the player collision target");
    require(f.blasts.empty(),"Volume did not expire after750 clocks");
    world.player_target={};world.targets.push_back({11,{0,10000,0},100,true});
    for(int kind:{10,11,12}) {
        f.spawn({50000,10000,0},0);
        FlightProjectile bomb{FlightWeapon::bomb,{0,10000,0},{},100,-1};
        bomb.type=kind;bomb.damage=kind==10?0:kind==11?600:200;f.projectiles.push_back(bomb);
        f.step(.02,{},world);total.clear();
        for(const auto& hit:f.hits)total[hit.actor_id]+=hit.damage;
        require(total[10]==(kind==10?25000:kind==11?1200:800) && total[11]==0,
                "Bomb did not deliver source direct plus first-contact volume damage");
        require(f.projectiles.empty() && f.blasts.empty(),"Static bomb volume survived its first actor contact");
    }
    f.spawn({50000,10000,0},0);
    const auto multistage=explosive_blast(false,17,true,200);
    f.blasts.push_back({{0,10000,0},0,0,{},multistage,FlightWeapon::missile});
    f.step(.2,{},world);total.clear();count.clear();
    for(const auto& hit:f.hits){total[hit.actor_id]+=hit.damage;++count[hit.actor_id];}
    require(count[10]==5 && count[11]==5 && total[10]==5000 && f.blasts.empty(),
            "Armed Raptor volume did not deliver five separate original20-clock stages");
    f.spawn({50000,10000,0},0);
    FlightProjectile penetrating{FlightWeapon::missile,{0,10000,-800},{0,0,81250},2,-1};
    penetrating.type=10;penetrating.guide_next=10000;penetrating.damage=100;
    f.projectiles.push_back(penetrating);world.targets[1].position.z=1000;
    f.step(.1,{},world);
    require(f.projectiles.size()==1 && f.hits.size()==2 && f.blasts.empty(),
            "Penetrating missile did not preserve original target exclusions");
    Flight stock,full;stock.spawn({0,10000,0},11111);stock.set_vehicle(3038);
    stock.inventory.slots.fill(0);stock.inventory.slots[0]=99;stock.pitch=.12;stock.roll=.23;
    full=stock;full.inventory.slots[4]=5;
    FlightWorld cannon_world;cannon_world.math_tables=&tables;
    cannon_world.weapon_assets.muzzles[0]={196,-706,3164};cannon_world.weapon_assets.missiles[1]={};
    FlightInput fire;fire.primary_fire=true;
    stock.step(.02,fire,cannon_world);full.step(.02,fire,cannon_world);
    require(stock.projectiles.size()==1 && full.projectiles.size()==1,"Havoc firing paths did not both emit a cannon round");
    const auto& a=stock.projectiles[0];const auto& b=full.projectiles[0];
    require(a.type==7 && b.type==7 && a.launch_pose==b.launch_pose,"Stock cannon lost original subtype or launch orientation");
    require(std::abs(a.position.x-b.position.x)<1e-6 && std::abs(a.position.y-b.position.y)<1e-6 &&
            std::abs(a.position.z-b.position.z)<1e-6,"Stock cannon muzzle differs from qualified full weapon path");
    std::cout<<"Super EPP penetration/exclusion, wall persistence, pulse creation, expiry and three-stage damage passed\n";
    std::cout<<"Bomb/mine first-contact volume damage, five-stage Raptor volume and penetrating missile passed\n";
    std::cout<<"Optimized/full Havoc cannon subtype7, muzzle origin and launch matrix agree\n";
}
