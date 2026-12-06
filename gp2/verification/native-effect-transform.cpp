#include "effect_transform.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){if(argc!=2)return 2;const auto t=load_steering_tables(argv[1]);int axis,angle,count=0;while(std::cin>>axis>>angle){steering::Matrix m{},expected{};for(auto&v:m)std::cin>>v;for(auto&v:expected)std::cin>>v;auto got=effect_rotate(t,m,axis,angle);if(got!=expected){std::cerr<<"rotation mismatch "<<count<<'\n';return 1;}++count;}std::cout<<count<<" source matrix rotations matched\n";}
