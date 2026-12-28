#include "mission_files.hpp"
#include "npc_projectile.hpp"
#include "world.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
// Inject a single constructor-qualified round. Use the production Scenario
// field loop and the campaign's actual pair masks for the resulting hits.
int main(int argc,char** argv) try {
    if(argc!=2)return 2;
    const std::filesystem::path assets=argv[1];
    auto files=load_mission_files(assets);
    auto city=load_world(assets/"world.bin");
    FlightWorld world;
    world.retail=&city.collision;
    world.weapon_assets=WeaponAssets::load(assets/"player-weapons.bin");
    for(auto [desc,paired]:{std::pair{14,false},std::pair{15,false},std::pair{14,true}}) {
        Scenario scenario(files.script,files.objectives,files.profiles,&world);
        for(auto& a:scenario.actors)a.active=false;
        const int owner=scenario.player_id;
        std::vector<int> ids;
        for(auto& a:scenario.actors) {
            if(a.id==owner || a.max_hull<=0)continue;
            a.active=true;a.order=0;a.actor_class=0;a.target=-1;a.max_hull=a.hull=10000;
            a.collision_class=1;a.radius=64;a.collision_half={64,64,64};
            a.position={0,1000000,1800.+3000*ids.size()};
            ids.push_back(a.id);if(ids.size()==2)break;
        }
        if(ids.size()!=2 || !city.collision.pair_mode(0x800,1))throw std::runtime_error("Fixture requires two actors and an opposing round");
        auto spec=npc_projectile_spec(desc,false,world.weapon_assets);
        Scenario::Round shot{{0,1000000,0},{0,0,spec.speed*1040./256},spec.lifetime/1040.,owner};
        shot.launch_clock=15;shot.type=spec.type;shot.damage=spec.damage;shot.weapon=spec.weapon;shot.phase=spec.phase;
        shot.actor_half=spec.half;shot.wall_half=spec.wall_half;shot.collision_class=0x800;shot.world_contact=false;
        // With a registered target the same trajectory must pass the
        // nearer actor and reach the selected one.
        if(paired) {
            shot.paired_target=ids[1];
            std::swap(ids[0],ids[1]);
        }
        auto& rounds=const_cast<std::vector<Scenario::Round>&>(scenario.rounds());rounds.push_back(shot);
        int hits=0,expiry=0;
        for(int f=0;f<30;++f) {
            scenario.tick(.02,{0,0,0},&world);
            if(f==0 && (rounds.size()!=1 || rounds[0].age_clock!=5 ||
                         std::abs(rounds[0].position.z-spec.speed*5./256)>1e-6))
                throw std::runtime_error("Wrong first-field launch age or position");
            for(const auto& impact:scenario.impacts()) {
                if(impact.expired){
                    if(impact.age_clock!=spec.lifetime)throw std::runtime_error("Wrong expiry clock");
                    ++expiry;continue;
                }
                if(hits>=2 || impact.actor_id!=ids[hits])throw std::runtime_error("Duplicate or out of order contact");
                ++hits;
            }
        }
        const int expected=desc==14?1:2;
        if(hits!=expected || expiry!=(desc==15) || !rounds.empty())throw std::runtime_error("Incorrect termination or penetration");
        for(int i=0;i<2;++i)if(scenario.actors[ids[i]].hull!=10000-(i<expected?spec.damage:0))
            throw std::runtime_error("Incorrect damage");
        std::cout<<"type "<<spec.type<<(paired?" paired":"")<<" ordered hits "<<hits<<" expiry events "<<expiry<<"\n";
    }
} catch(const std::exception& error){std::cerr<<error.what()<<"\n";return 1;}
