#include "session.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
namespace {
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
// Original PAL Movie8 constructor words and clock22530 state. These are
// verification expectations only; production derives bytes from the disc.
constexpr std::array<std::uint32_t,8> depths={0x00808021,0xac620000,0x8e020040,0x34630004,
                                            0x00031823,0x34020018,0xa7a20096,0};
constexpr int first[]={15623,15361,15739,15317,15695,15017,15235,15741};
struct Expected {steering::Vector position,velocity;int next,chosen;};
constexpr Expected states[]={
    {{520642,-116100,-388809},{-56,0,-4666},22623,79},
    {{536591,-116100,-379748},{17,0,-4665},22561,81},
    {{506212,-116100,-373017},{-127,0,-4664},22539,80},
    {{538495,112005,-294228},{549,-1869,-5169},26117,5},
    {{639932,-108912,-366346},{1211,18,10172},22795,6},
    {{450315,-108715,-375591},{-6324,2,-7483},22617,7},
    {{606272,-123155,-422812},{9273,-48,-1166},22735,5},
    {{551152,-123512,-427483},{-3306,-2,-8208},22541,6}
};
}
int main(int argc,char**argv)try {
    if(argc!=3)throw std::runtime_error("Expected Movie8 and Story25 asset directories");
    SDL_Init(SDL_INIT_AUDIO);
    double error=0;
    {
    auto world=load_world(std::filesystem::path(argv[1])/"world.bin");
    MissionAudio audio(std::filesystem::path(argv[1])/"audio");
    Session movie(world,argv[1],audio,false);
    for(int i=0;i<722;++i)movie.field(0);
    for(int i=0;i<8;++i) {
        const auto& a=movie.scenario.actors.at(i+5).steering;
        require(std::uint32_t(a.visible_depth)==depths[i],"ordinary Movie8 initial drawable depth");
        require(a.next_callback==first[i],"ordinary Movie8 constructor deadline");
    }
    for(int i=722;i<1083;++i)movie.field(0);
    for(int i=0;i<8;++i) {
        const auto& a=movie.scenario.actors.at(i+5);
        const auto p=flight_math::fixed(a.position);
        require(a.steering.motion.velocity==states[i].velocity,"ordinary Movie8 velocity");
        require(a.steering.next_callback==states[i].next && a.steering.chosen==states[i].chosen,
                "ordinary Movie8 callback/formation choice");
        for(int k=0;k<3;++k)error=std::max(error,std::abs(p[k]+states[i].velocity[k]*4./256-states[i].position[k]));
    }
    require(error<=1,"ordinary Movie8 clock-adjusted position");
    movie.field(8);movie.field(0,true);
    for(int i=0;i<722;++i)movie.field(0);
    for(int i=0;i<8;++i)
        require(std::uint32_t(movie.scenario.actors.at(i+5).steering.visible_depth)==depths[i],
                "Movie8 restart reconstructs source allocator state");
    }
    auto low_world=load_world(std::filesystem::path(argv[2])/"world.bin");
    MissionAudio low_audio(std::filesystem::path(argv[2])/"audio");
    Session low(low_world,argv[2],low_audio,false);
    for(auto [id,value]:std::array<std::pair<int,std::uint32_t>,4>{{{10,0x08025c6f},{11,0xa7a00206},
                                                                 {5,0x02402821},{6,0x27a40028}}})
        require(std::uint32_t(low.scenario.actors.at(id).steering.visible_depth)==value,
                "ordinary Low Orbit source allocation depth");
    std::cout<<"PASS ordinary Movie8: eight initial depths/deadlines, eight ship trajectories, "
             <<"24 velocity components and escort choices; max adjusted error "<<error
             <<". Restart repeats the depths. Low Orbit: four independently captured constructor depths.\n";
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
