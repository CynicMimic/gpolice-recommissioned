#include "../placed_turret.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){auto tables=load_steering_tables(argv[1]);int row,raw,mask,heading,orbital,player;steering::Vector origin;while(std::cin>>row>>raw>>mask>>origin[0]>>origin[1]>>origin[2]>>heading>>orbital>>player){std::vector<PlacedTurretTarget> t(8);for(auto& a:t)std::cin>>a.id>>a.side>>a.position[0]>>a.position[1]>>a.position[2];std::cout<<placed_turret_target(tables,row,raw,mask,origin,heading,orbital,player,t)<<'\n';}}
