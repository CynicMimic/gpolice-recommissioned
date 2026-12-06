#include "player_view.hpp"
#include <array>
#include <cmath>
#include <iostream>

using namespace woj::mission;

int main() {
    int tilt,shake_yaw,shake_pitch;
    while(std::cin>>tilt>>shake_yaw>>shake_pitch) {
        std::array<int,9> m;
        for(auto& component:m)if(!(std::cin>>component))return 2;
        Flight f;
        f.inventory.vehicle=PlayerVehicle::venom;
        f.view_mode=1;f.camera_tilt=tilt;
        f.yaw=std::atan2(m[6],m[8]);
        f.pitch=std::atan2(m[7],std::hypot(m[6],m[8]));
        f.roll=std::atan2(-m[1],m[4]);
        constexpr double angle=6.283185307179586/65536;
        const auto c=player_camera(f,true,shake_yaw*angle,-shake_pitch*angle);
        for(const Vec3 axis:std::array<Vec3,3>{{{16384,0,0},{0,16384,0},{0,0,16384}}}) {
            const auto v=view_axis_offset({},c.yaw,c.pitch,c.roll,axis);
            std::cout<<std::lround(v.x)<<' '<<std::lround(v.y)<<' '<<std::lround(v.z)<<' ';
        }
        std::cout<<'\n';
    }
}
