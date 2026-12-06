#include "destruction_feedback.hpp"
#include <iostream>
using namespace woj::mission;
int main() {
    char kind;
    while(std::cin>>kind) {
        if(kind=='B') {CameraShake s;int strength,distance,fields;std::cin>>strength>>distance>>fields;s.trigger(strength,distance);for(int i=0;i<fields;++i)s.advance([]{return 0;},false);std::cout<<s.amplitude<<' '<<s.active<<' '<<s.blur_shock<<'\n';}
        if(kind=='T') {int strength,distance;std::cin>>strength>>distance;CameraShake s;const bool hit=s.trigger(strength,distance);std::cout<<hit<<' '<<s.amplitude<<' '<<s.yaw<<' '<<s.pitch<<' '<<s.active<<'\n';}
        if(kind=='S') {CameraShake s;int active,vibration,r[3],at=0;std::cin>>s.amplitude>>s.yaw>>s.pitch>>s.sign>>active>>vibration>>r[0]>>r[1]>>r[2];s.active=active;s.advance([&]{return r[at++];},vibration);std::cout<<s.amplitude<<' '<<s.yaw<<' '<<s.pitch<<' '<<s.sign<<' '<<s.active<<' '<<at<<'\n';}
        if(kind=='F') {int start,clock;std::cin>>start>>clock;DestructionFlash f{start};std::cout<<f.intensity(clock)<<'\n';}
    }
}
