#include "steering.hpp"
#include <iostream>
using namespace woj::mission::steering;
int main(){int x,y,z,visible,family,period,interval,cases=0;while(std::cin>>x>>y>>z>>visible>>family>>period>>interval){Actor a;a.position={x,y,z};a.visible=visible;a.motion.family=family;OrbitalTiming timing;OrbitalView view;view.far_depth=-1;timing.view=&view;int calls=0;run_clock(a,0,[&](int){++calls;},&timing);if(a.motion.period!=period||a.motion.interval!=interval||a.visible!=visible||calls!=1||a.next_callback!=interval){std::cerr<<"Mismatch "<<cases<<'\n';return 1;}++cases;}std::cout<<"PASS "<<cases<<" original retained-visibility orbital periods\n";return cases==1024?0:2;}
