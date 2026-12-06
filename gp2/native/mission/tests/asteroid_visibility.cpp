#include "../asteroid.hpp"
#include "../collision.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    auto world=load_collision(argv[1]);
    AsteroidPlayer p;p.world=&world;
    while(std::cin>>p.view.eye[0]>>p.view.eye[1]>>p.view.eye[2]) {
        for(auto& n:p.view_basis)std::cin>>n;
        for(auto& n:p.view.projection)std::cin>>n;
        std::cin>>p.view.depth_scale>>p.view.far_depth;
        Asteroid a;int scale;
        for(int& n:a.position)std::cin>>n;
        std::cin>>a.sector>>scale;
        std::cout<<Asteroids::in_view(p,a,scale)<<'\n';
    }
}
