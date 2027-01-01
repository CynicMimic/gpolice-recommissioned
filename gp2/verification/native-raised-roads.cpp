#include "collision.hpp"
#include "steering_road.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv) {
    std::size_t placements=0,removed=0,surfaces=0;
    for(int n=1;n<argc;++n) {
        const std::filesystem::path dir(argv[n]);
        auto roads=RoadMap::load(dir/"road-map.bin");
        const auto city=load_collision(dir/"collision.bin");
        std::ifstream in(dir/"original.txt");
        int model;
        while(in>>model) {
            int region,x,y,z,dx,dz,count;
            in>>region>>x>>y>>z>>dx>>dz>>count;
            std::set<std::array<int,2>> expected;
            for(int i=0;i<count;++i) {
                int px,pz;
                in>>px>>pz;
                expected.insert({px,pz});
            }
            std::array<RoadMap::Point,4> points;
            for(auto& p:points) {
                int x,z,h;
                in>>x>>z>>h;
                p={x*16384+8192,h,z*16384+8192};
            }
            std::array<RoadMap::Surface,4> before,after;
            for(auto* group:{&before,&after})for(auto& row:*group)
                in>>row.tile>>row.rotation>>row.height;
            if(!in)throw std::runtime_error("Incomplete PAL record");
            auto compare=[&](const auto& rows) {
                for(unsigned i=0;i<4;++i) {
                    const auto s=roads.surface(region,points[i]),e=rows[i];
                    if(s.tile!=e.tile || s.height!=e.height || s.rotation!=e.rotation) {
                        std::cerr<<dir<<" SHP "<<model<<" at "<<x<<" "<<z<<" index "<<i
                                 <<" got "<<s.tile<<" "<<s.rotation<<" "<<s.height
                                 <<" want "<<e.tile<<" "<<e.rotation<<" "<<e.height<<"\n";
                        throw std::runtime_error("Road query");
                    }
                    ++surfaces;
                }
            };
            compare(before);
            for(int i=0;i<2;++i) {
                roads.remove_upper(city,region,model,{x,y,z},dx,dz);
                if(roads.removed_upper!=expected)throw std::runtime_error("Overlay keys");
                compare(after);
            }
            roads.removed_upper.clear();
            compare(before);
            ++placements;
            removed+=count;
        }
        if(!in.eof())throw std::runtime_error("Missing original records");
    }
    std::cout<<argc-1<<" maps, "<<placements<<" placements, "<<removed<<" upper cells, "
             <<surfaces<<" surface checks\n";
    return placements==77 && removed==186 && surfaces==1232?0:1;
}
