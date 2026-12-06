#include "vehicle_raptor.hpp"
#include <iostream>
int main(int argc,char**argv) {
    if(argc!=2)return 1;const auto t=woj::mission::load_steering_tables(argv[1]);
    int heading;woj::mission::steering::Vector normal;
    while(std::cin>>heading>>normal[0]>>normal[1]>>normal[2]) {
        for(auto x:woj::mission::raptor_foot_rotation(t,heading,normal))std::cout<<x<<' ';
        std::cout<<'\n';
    }
}
