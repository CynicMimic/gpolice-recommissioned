#include "effects.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int duration,age,r,g,b,angle,velocity,steps,rotation,red,green,blue,n=0;while(std::cin>>duration>>age>>r>>g>>b>>angle>>velocity>>steps>>rotation>>red>>green>>blue){MeshEffect e;e.duration=duration;e.fade=true;e.fade_rgb={r,g,b};e.rotation=angle;e.angular_velocity=velocity;for(int k=1;k<=steps;++k)e.advance(k*20);if(e.rotation!=rotation || e.shade(age,0)!=red || e.shade(age,1)!=green || e.shade(age,2)!=blue){std::cerr<<"Mismatch "<<n<<'\n';return 1;}++n;}std::cout<<n<<" original RGB/scalar-spin cases matched\n";}
