#include "../raptor_guns.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){if(argc!=2)return 2;auto t=load_steering_tables(argv[1]);steering::Vector p,h;int aim,yaw,roll,pitch,secondary;while(std::cin>>p[0]>>p[1]>>p[2]>>h[0]>>h[1]>>h[2]>>aim>>yaw>>roll>>pitch>>secondary){auto result=raptor_muzzle(t,p,{},steering::body_matrix(t,roll,pitch,yaw),h,aim,secondary);std::cout<<result[0]<<' '<<result[1]<<' '<<result[2]<<'\n';}}
