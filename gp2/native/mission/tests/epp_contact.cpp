#include "projectile_epp.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
    if(argc!=2)return 2;
    const auto tables=load_steering_tables(argv[1]);
    int type;steering::Vector v,n;
    while(std::cin>>type>>v[0]>>v[1]>>v[2]>>n[0]>>n[1]>>n[2]) {
        auto surface=v;
        if(type==1 || type>=10)surface=epp_surface_velocity(tables,v,n,type==1);
        for(auto x:surface)std::cout<<x<<' ';
        std::cout<<(type==1?10:type)<<' '<<(type==1 || (type>=10&&type<=20))<<' ';
        const bool pulse=epp_maintenance(type,v);
        std::cout<<type<<' '<<v[1]<<' '<<pulse<<'\n';
    }
}
