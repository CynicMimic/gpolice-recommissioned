// Inspect the same private GPed formation mission used by gped-pal-actions.py.
#include "mission_files.hpp"
#include "flight_geometry.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const auto files=load_mission_files(argv[1]);
    auto tables=load_steering_tables(std::filesystem::path(argv[1])/"steering.bin");
    FlightWorld world;
    world.math_tables=&tables;
    Scenario s(files.script,files.objectives,files.profiles,&world);
    auto require=[](bool pass,const char* detail){if(!pass)throw std::runtime_error(detail);};
    const auto& a=s.actors.at(5);
    const auto& wing=s.actors.at(6);
    const auto& distant=s.actors.at(7);
    using namespace flight_math;
    const Vec3 survey{6832128,2030,2546752};
    auto coords=[](Vec3 p){return fixed(p);};
    require(a.active && coords(a.position)==coords(add(survey,{0,12000,0})),"world offset");
    require(wing.active && coords(wing.position)==coords(add(survey,{0,14000,-32000})),"yaw-local offset");
    require(std::uint16_t(std::lround(wing.yaw/angle_unit))==32768,"yaw reference and turn units");
    require(coords(wing.spawn)!=coords(wing.position),"temporary placement persisted");
    const auto random=coords(sub(distant.position,survey));
    require(distant.order==48 && distant.target==7,"GoCrazy target");
    require(std::abs(random[0])<=180000 && std::abs(random[1])<=96000 && std::abs(random[2])<=1000000 &&
            random[0]%1000==0 && random[1]%1000==0 && random[2]%1000==0,"narrow random placement");
    require(a.hull==100 && wing.hull==wing.max_hull*(10000/a.shield_reference)/100,"shield transfer");
    require(!a.arn_collision && s.flag(1) && s.barossa_shield==6500,"collision removal or shield notification");
    require(s.relative_motion==steering::Vector{40,-30,20},"orbital velocity words");
    std::cout<<"Spawn heading "<<std::uint16_t(std::lround(wing.yaw/angle_unit))<<", random XYZ "
             <<random[0]<<" "<<random[1]<<" "<<random[2]<<", hull "<<wing.hull<<"\n";
    const auto player=s.actors.at(s.player_id).position;
    for(int i=0;i<51;++i)s.tick(.02,player);
    auto view=s.scriptedView();
    require(view && coords(view->eye)==coords(add(a.position,{10000,11000,12000})),"camera eye");
    require(s.messages.size()==1 && s.messages.front().training && s.flag(2),"training message and mission variable");
    for(int i=0;i<100;++i)s.tick(.02,player);
    require(a.arn_collision && !s.scriptedView(),"collision restoration or camera return");
    require(coords(distant.spawn)==coords(survey) && distant.order==55 &&
            distant.move_offset==steering::Vector{4000,1000,-3000},"teleport or offset move order");
    require(s.objective[0]==ObjectiveState::complete,"formation objective");
    const auto pos=distant.position;
    std::cout<<"MoveOffset displacement "<<pos.x-survey.x<<" "<<pos.y-survey.y<<" "<<pos.z-survey.z<<"\n";
    require(length(sub(pos,survey))>0 && dot(sub(pos,survey),{4000,1000,-3000})>0,"move toward offset");
}
