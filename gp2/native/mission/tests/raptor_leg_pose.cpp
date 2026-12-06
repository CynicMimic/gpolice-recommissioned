#include "vehicle_raptor.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=2)return 1;auto t=woj::mission::load_steering_tables(argv[1]);
    woj::mission::steering::Vector hip,foot;int upper,lower;unsigned side;
    while(std::cin>>hip[0]>>hip[1]>>hip[2]>>foot[0]>>foot[1]>>foot[2]>>upper>>lower>>side) {
        auto p=woj::mission::raptor_leg_pose(t,hip,foot,upper,lower,side);
        for(auto v:p.joint)std::cout<<v<<' ';
        for(auto v:p.angles)std::cout<<v<<' ';
        for(auto offset:{0,3})for(auto v:woj::mission::raptor_limb_matrix(t,p.angles[offset],p.angles[offset+1]))std::cout<<v<<' ';
        std::cout<<'\n';
    }
}
