// Equal-input and crossed-input checks for PAL GP3DGR 800dd388.
// All records are numeric. Keep full per-draw logs in the private kit.
#include "steering.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

using namespace woj::mission::steering;

namespace {
void check_cut(const View& pal, Vector pal_center, const View& host, Vector host_center,
               int radius, unsigned expected_rejections, int id) {
    // Cross the centre, eye and basis independently, PAL first for each.
    unsigned rejected=0,bit=1;
    for(auto center:{pal_center,host_center})for(auto eye:{pal.eye,host.eye}) {
        for(auto view:{pal,host}) {
            view.eye=eye;
            if(!view.drawable_visible(center,radius))rejected|=bit;
            bit<<=1;
        }
    }
    if(rejected!=expected_rejections)
        throw std::runtime_error("Prior view crossover for pilot "+std::to_string(id));
}
}

int main(int argc, char** argv) try {
    if(argc==2 && std::string(argv[1])=="--classify") {
        View view;
        Vector center;
        int radius,side;
        while(std::cin>>radius) {
            std::cin>>side;
            for(auto& n:center)std::cin>>n;
            for(auto& n:view.eye)std::cin>>n;
            for(auto& n:view.projection)std::cin>>n;
            if(!std::cin)throw std::runtime_error("Incomplete frustum sample");
            std::cout<<view.classify(center,radius,side)<<'\n';
        }
        return std::cin.eof() && std::cout ? 0 : 2;
    }
    if(argc!=1)return 2;
    // S01, deadline 5450. PAL drew at 5448, native sampled at 5428.
    check_cut({{6602302,27898,2223871},{2543,0,-2067,182,4085,225,1319,-149,1623}},
              {6592347,21359,2215883},
              {{6601087,27963,2222343},{2543,0,-2067,181,4085,223,1319,-148,1623}},
              {6592412,21354,2215789},11988,0x33,72);
    // Deadline 5950. PAL drew at 5919, native sampled at 5948.
    check_cut({{6630917,26363,2259847},{2540,0,-2071,197,4083,241,1320,-160,1620}},
              {6642561,22007,2258961},
              {{6632679,26269,2262062},{2540,0,-2071,194,4084,239,1321,-159,1620}},
              {6642475,21939,2257639},4167,0xc0,71);
    std::cout<<"PASS S01 previous-view crossovers for pilots 72 and 71\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
