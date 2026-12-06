#include "aircraft_contact.hpp"
#include <iostream>
using namespace woj::mission::steering;
int main(){int dead,count=0;Vector v,n,d,expected;while(std::cin>>dead){for(auto& x:v)std::cin>>x;for(auto& x:n)std::cin>>x;for(auto& x:d)std::cin>>x;for(auto& x:expected)std::cin>>x;if(aircraft_contact_velocity(v,n,dead,d)!=expected){std::cerr<<"Mismatch "<<count<<'\n';return 1;}++count;}std::cout<<"PASS "<<count<<" original aircraft contact velocities\n";return count==2048?0:2;}
