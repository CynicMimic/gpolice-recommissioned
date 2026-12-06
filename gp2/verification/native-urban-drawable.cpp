#include "session.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

int main(int argc,char** argv)try {
    if(argc!=2)return 2;
    int coarse=0,draws=0;
    std::string kind;
    while(std::cin>>kind) {
        steering::View view;
        steering::Vector point{};
        int radius,expected;
        if(kind=="range") {
            // With zero projection every point passes the inner frustum.
            view.eye={4000000,0,8000000};
            int dx,dz;
            std::cin>>dx>>dz>>radius>>expected;
            point={view.eye[0]+dx,0,view.eye[2]+dz};
            ++coarse;
        } else if(kind=="draw") {
            for(int& x:point)std::cin>>x;
            for(int& x:view.eye)std::cin>>x;
            std::cin>>radius>>view.far_depth>>view.depth_scale;
            for(auto& x:view.projection)std::cin>>x;
            std::cin>>expected;
            ++draws;
        } else throw std::runtime_error("Unknown drawable fixture row");
        if(!std::cin || view.drawable_visible(point,radius)!=bool(expected))
            throw std::runtime_error("PAL drawable eligibility mismatch");
    }
    if(coarse!=925 || draws!=120)throw std::runtime_error("Incomplete drawable capture");
    SDL_Init(SDL_INIT_AUDIO);
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    for(int f=1;f<=645;++f) {
        session.field(0);
        const auto& actor=session.scenario.actors.at(56);
        if(f==644 && (actor.steering.visible || actor.steering.next_callback!=13400))
            throw std::runtime_error("Movie 2 approach before entering range");
        if(f==645 && (!actor.steering.visible || actor.steering.next_callback!=13450))
            throw std::runtime_error("Movie 2 approach after entering range");
    }
    std::cout<<coarse<<" PAL coarse-range cases, "<<draws<<" live PAL drawable flags; "
             <<"ordinary Movie 2 aircraft 56 crosses range at the 13,400 callback on the native field clock\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
