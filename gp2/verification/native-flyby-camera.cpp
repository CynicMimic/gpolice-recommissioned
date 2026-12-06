#include "player_view.hpp"
#include <iostream>

using namespace woj::mission;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const auto tables=load_steering_tables(argv[1]);
    Flight f;
    f.inventory.vehicle=PlayerVehicle::venom;
    f.venom_started=true;
    int entering;
    while(std::cin>>entering) {
        std::cin>>f.position.x>>f.position.y>>f.position.z;
        int vx,vy,vz;
        std::cin>>vx>>vy>>vz;
        f.velocity={vx*(1040./256),vy*(1040./256),vz*(1040./256)};
        for(auto& component:f.venom_basis)if(!(std::cin>>component))return 2;
        place_flyby(f,tables,entering!=0);
        std::cout<<int(f.flyby_eye.x)<<' '<<int(f.flyby_eye.y)<<' '<<int(f.flyby_eye.z)<<'\n';
    }
}
