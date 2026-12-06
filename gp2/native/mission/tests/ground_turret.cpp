#include "../ground_turret.hpp"
#include <iostream>
using namespace woj::mission;
int main(){int row,period;unsigned seed;GroundTurret a;int elapsed,acquired;TurretAim aim;while(std::cin>>row>>period>>seed>>a.yaw>>a.pitch>>a.yaw_rate>>a.pitch_rate>>a.body_pitch>>a.burst>>a.search_delay>>elapsed>>acquired>>aim.yaw>>aim.pitch>>aim.range){GroundTurretSpec s;s.row=row;s.interval=period;int shot=a.update(s,elapsed,aim,acquired==1 || (acquired==2 && a.search_delay<=0),seed,acquired==2 && a.search_delay<=0);std::cout<<a.yaw<<' '<<a.pitch<<' '<<a.yaw_rate<<' '<<a.pitch_rate<<' '<<a.body_pitch<<' '<<a.burst<<' '<<a.search_delay<<' '<<a.release_target<<' '<<shot<<' '<<seed<<'\n';}}
