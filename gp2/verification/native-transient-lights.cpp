#include "transient_light.hpp"
#include <iostream>
#include <string>
using namespace woj::mission;
int main() {
    char kind;int n=0;
    while(std::cin>>kind) {
        if(kind=='C') {
            int age,player,type,period,r,g,b;std::string family;
            std::cin>>age>>player>>family>>type>>period>>r>>g>>b;
            FlightImpact hit{};
            hit.type=type;hit.weapon=family.substr(0,4)=="bomb"?FlightWeapon::bomb:FlightWeapon::missile;
            hit.age_clock=age;hit.actor_id=family.find("actor")!=std::string::npos?1:-1;
            const auto source=missile_contact_light(hit,player,100);
            const auto light=source.light(100);
            if(period!=source.duration || (period && light.colour!=std::array<int,3>{r,g,b}))return 1;
        } else {
            int duration,age,radius;std::cin>>duration>>age>>radius;
            if(TransientLight{{},123,duration}.light(123+age).radius!=radius)return 1;
        }
        ++n;
    }
    std::cout<<n<<" original missile/bomb light and radius samples matched\n";
    return n==0;
}
