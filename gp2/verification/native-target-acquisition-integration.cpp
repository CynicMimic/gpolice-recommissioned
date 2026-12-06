#include "flight.hpp"
#include "steering.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int run(const SteeringTables& tables,bool space,int slot,Vec3 position,bool excluded=false,bool wall=false,int visible=-1) {
 Flight f;f.set_vehicle(space?953:3038);f.inventory.secondary=slot;f.inventory.slots[slot]=50;
 FlightWorld w;w.space=space;w.math_tables=&tables;w.targets.push_back({7,position,1000,true,{1000,1000,1000},{},0,excluded});
 if(visible>=0){w.targets.front().render_model=5017;w.effect_visible=[visible](Vec3,int model,int scale){if(model!=5017 || scale!=256)throw std::runtime_error("visibility model/scale");return visible!=0;};}
 if(wall)w.solids.push_back({{-20000,-20000,20000},{20000,20000,21000}});
 for(int i=0;i<130;++i){f.position={};f.velocity={};f.yaw=f.pitch=f.roll=0;f.corsair.basis={16384,0,0,0,16384,0,0,0,16384};f.step(.02,{},w);if(f.aimed_actor==7)return i;}
 return -1;
}
int main(int argc,char**argv){if(argc!=2)return 2;const auto t=load_steering_tables(argv[1]);auto check=[&](const char* name,int got,bool acquired){std::cout<<name<<" first-lock-field "<<got<<'\n';if((got>=0)!=acquired)throw std::runtime_error(name);};
 check("urban formerly outside narrow cone",run(t,false,2,{10000,646,50000}),true);
 check("urban exclusive aperture edge",run(t,false,2,{20000,646,50000}),false);
 check("urban renderer eligibility through collision wall",run(t,false,2,{10000,646,50000},false,true),true);
 check("urban excluded target marker",run(t,false,2,{0,646,50000},true),false);
 check("urban behind camera",run(t,false,2,{0,646,-50000}),false);
 check("orbital ordinary wide aperture",run(t,true,1,{20000,646,100000}),true);
 check("Starburst small aperture rejection",run(t,true,2,{4000,646,100000}),false);
 check("Starburst small aperture acquisition",run(t,true,2,{3000,646,100000}),true);
 check("Starburst extended depth",run(t,true,2,{0,646,500000}),true);
 check("orbital ordinary depth limit",run(t,true,1,{0,646,500000}),false);
 check("original drawable visibility clears lock",run(t,false,2,{0,646,50000},false,false,0),false);
 check("original drawable visibility permits lock",run(t,false,2,{0,646,50000},false,false,1),true);
 std::cout<<"PASS 12 bounded native target-acquisition scenarios\n";
}
