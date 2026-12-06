#include "../dome_route.hpp"
#include "../steering.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){if(argc!=2)return 2;auto t=load_steering_tables(argv[1]);CollisionGate gate;int region,opened,heading;steering::Vector point;while(std::cin>>region>>gate.source>>gate.destination>>gate.yaw>>gate.width>>opened>>gate.position[0]>>gate.position[1]>>gate.position[2]>>point[0]>>point[1]>>point[2]>>heading){gate.open=opened;std::cout<<raptor_gate_region({gate},region,point,steering::heading_matrix(t,heading))<<'\n';}}
