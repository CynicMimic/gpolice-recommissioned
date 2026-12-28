#include "scripted_camera.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char** argv) try {
    if(argc!=2) return 2;
    const auto tables=load_steering_tables(argv[1]);
    steering::Vector eye{},target{},offset{};
    int kind,flags,mode,count=0;
    while(std::cin>>kind>>flags>>mode) {
        for(auto* v:{&eye,&target,&offset}) for(auto& n:*v) std::cin>>n;
        auto view=scripted_camera(tables,eye,target,kind,flags==1,mode,offset);
        for(auto n:flight_math::fixed(view.eye)) {int value; if(!(std::cin>>value) || value!=n) return 1;}
        for(auto n:view.basis) {int value; if(!(std::cin>>value) || value!=n) return 1;}
        ++count;
    }
    if(!count) return 1;
    std::cout<<count<<" original camera positions and orientation matrices matched\n";
} catch(const std::exception& e) {std::cerr<<e.what()<<"\n";return 1;}
