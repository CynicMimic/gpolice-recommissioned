#include "../collision_road.hpp"
#include <iostream>

int main(int argc, char** argv) {
    using namespace woj::mission;
    if(argc!=2)return 2;
    const auto tables=load_steering_tables(argv[1]);
    int model,yaw,previous;
    CollisionVector v{},n{};
    while(std::cin>>model) {
        for(int& q:v)std::cin>>q;
        for(int& q:n)std::cin>>q;
        std::cin>>yaw>>previous;
        if(model==782) {
            v=road_impact(tables,v,n);
            yaw=road_impact_heading(tables,yaw,previous,n);
        } else v=impact_velocity(v,n,model);
        std::cout<<v[0]<<' '<<v[1]<<' '<<v[2]<<' '<<yaw<<'\n';
    }
}
