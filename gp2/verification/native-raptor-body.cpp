// Compare Testing Ground enemy body registration against retail-raptor-body.py.
#include "flight_geometry.hpp"
#include "session.hpp"
#include <iostream>
#include <stdexcept>

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)throw std::runtime_error("Usage: woj-raptor-body-check S14 < vectors");
    const auto files=load_mission_files(argv[1]);
    const Scenario game(files.script,files.objectives,files.profiles,nullptr,false,nullptr,1,true);
    const auto& enemy=game.actors.at(9);
    const auto& player=game.actors.at(game.player_id);
    if(enemy.actor_class!=15 || enemy.model!=2927 || player.model!=3483 || player.collision_class!=1)
        throw std::runtime_error("Expected Testing Ground and the player collider");
    for(int i=0;i<17;++i) {
        unsigned flags,body;
        int x,y,z,dx,dy,dz;
        if(!(std::cin>>flags>>body>>x>>y>>z>>dx>>dy>>dz) || (i && (flags&15)!=unsigned(i-1)))
            throw std::runtime_error("Missing PAL registration");
        if(i==0 && (flags!=enemy.steering.profile_flags || body!=enemy.collision_class ||
                     x!=enemy.collision_half.x || y!=enemy.collision_half.y || z!=enemy.collision_half.z ||
                     dx || dy!=enemy.collision_y_offset() || dz))
            throw std::runtime_error("Expected PAL Raptor class "+std::to_string(body)+
                                     ", got "+std::to_string(enemy.collision_class));
        if(craft_collision_class(15,flags)!=body)throw std::runtime_error("Incorrect Raptor team");
    }
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Extra input");
    const auto world=load_world(std::filesystem::path(argv[1])/"world.bin");
    auto contact=[&](double y) {
        return flight_math::retail_projectile_actor(world.collision,2,{0,y,-8000},{0,0,520000},32,700,
                                                    enemy.collision_class,{},{},enemy.collision_half);
    };
    if(contact(0)>1 || contact(1699)>1 || contact(1701)<=1)
        throw std::runtime_error("Unexpected player projectile contact");
    std::cout<<"17 PAL Raptor registrations, player and three projectile traces passed\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
