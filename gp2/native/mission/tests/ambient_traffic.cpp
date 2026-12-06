#include "../ambient_traffic.hpp"
#include <iostream>

int main(int argc,char** argv) {
    using namespace woj::mission;
    if(argc!=3)return 2;
    auto traffic=AmbientTraffic::load(argv[1]);
    auto t=load_steering_tables(argv[2]);
    char op;std::vector<AmbientTraffic::Point> occupied;
    auto read=[](auto& pt){for(auto& v:pt)std::cin>>v;};
    auto write=[](auto pt){for(auto v:pt)std::cout<<' '<<v;};
    while(std::cin>>op) {
        if(op=='B') {
            int count;std::cin>>count;occupied.resize(count);
            for(auto& p:occupied)read(p);
            continue;
        }
        if(op=='F') {
            unsigned seed;int region;
            AmbientTraffic::View v;AmbientTraffic::Point out{};
            std::cin>>seed>>region;read(v.eye);read(v.nose);
            const bool found=traffic.find(t,region,v,occupied,seed,out);
            std::cout<<found<<' '<<seed;if(found)write(out);
        } else if(op=='P') {
            unsigned seed;int region,now;AmbientTraffic::Point p;
            AmbientTraffic::Slot s;std::cin>>seed>>region>>now>>s.flying;read(p);
            traffic.place(s,t.roads,region,p,now,seed);
            auto& d=s.road;
            std::cout<<seed<<' '<<s.model<<' '<<d.heading<<' '<<d.clearance<<' '<<d.cruise<<' '<<d.interval;
            write(d.position);write(d.velocity);write(s.destination);
        } else return 2;
        std::cout<<'\n';
    }
}
