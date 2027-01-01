#include "steering_road.hpp"
#include "steering.hpp"
#include "collision.hpp"
#include "steering_traffic.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <string>

namespace woj::mission {
RoadMap RoadMap::load(const std::filesystem::path& path) {
    RoadMap map;
    std::ifstream in(path,std::ios::binary);
    if (!in) return map;
    char magic[8];
    if (!in.read(magic,8) || (std::string(magic,8)!=std::string("WOJLAN1\0",8) &&
                               std::string(magic,8)!=std::string("WOJLAN2\0",8)))
        throw std::runtime_error("Invalid road map");
    auto read=[&](unsigned bytes) {
        unsigned result=0;
        for (unsigned i=0;i<bytes;++i) {
            const int c=in.get();
            if (c==EOF) throw std::runtime_error("Truncated road map");
            result|=unsigned(c)<<(i*8);
        }
        return static_cast<int>(result);
    };
    const int templates=read(4), regions=read(4);
    if (templates<1 || templates>114 || regions<1 || regions>64) throw std::runtime_error("Invalid road map counts");
    std::array<bool,114> known{};
    for (int i=0;i<templates;++i) {
        const int id=read(1);
        if (id>=114 || known[id]) throw std::runtime_error("Invalid lane template");
        known[id]=true;
        for (auto& value:map.lanes[id]) value=read(1);
        if(magic[6]=='2')for(auto& value:map.junctions[id])value=read(1);
    }
    auto surface=[&] {
        Surface s{read(1),read(1),read(4)};
        if (s.tile>=114 || !known[s.tile] || s.rotation>=4) throw std::runtime_error("Invalid road tile");
        return s;
    };
    for (int i=0;i<regions;++i) {
        Region r;
        r.x0=read(4);r.z0=read(4);r.width=read(4);r.height=read(4);
        if (r.width<=0 || r.height<=0 || r.width>1024 || r.height>1024)
            throw std::runtime_error("Invalid road region bounds");
        r.cells.resize(r.width*r.height);
        for (auto& cell:r.cells) cell={surface(),surface()};
        map.regions.push_back(std::move(r));
    }
    if (in.peek()!=EOF) throw std::runtime_error("Trailing road map data");
    return map;
}
int RoadMap::camera_region(Point eye) const {
    // MAING 80098c5c reads the padded GRD. The outer coarse cell (eight
    // road tiles) on each side is excluded, even at the edge of the map.
    // Both endpoints belong to the dome. The first match wins a shared edge.
    const auto inside=[](int value,int origin,int size) {
        const auto offset=std::int64_t(value)-std::int64_t(origin)*16384;
        return offset>=131072 && offset<=std::int64_t(size)*16384-131072;
    };
    for(std::size_t i=0;i<regions.size();++i) {
        const auto& r=regions[i];
        if(inside(eye[0],r.x0,r.width) && inside(eye[2],r.z0,r.height))return int(i);
    }
    return 0;
}
void RoadMap::remove_upper(const CollisionData& city,int region,int shape,Point p,int half_x,int half_z) const {
    if(region<0 || std::size_t(region)>=regions.size() || std::size_t(region)>=city.regions.size())return;
    const auto& r=regions[region];
    const int mx=(p[0]>>15)*32768+16384,mz=(p[2]>>15)*32768+16384;
    // 800e1390 finds the medium GRD instance within 256 units, even when
    // the MOB and instance lie on different sides of a 128-unit key.
    for(const auto& v:city.regions[region]) {
        if(v.cell_kind!=1 || v.cell[0]!=mx || v.cell[2]!=mz || v.shape!=shape ||
           std::abs(v.center[0]-p[0])>=256 || std::abs(v.center[2]-p[2])>=256)continue;
        // The medium instance determines orientation, not the MOB flags.
        // Sector colliders are clipped to the cell. Recover the matching
        // quarter-turn but test centers against the original 800e37c0 box.
        const auto fits=[&](int x,int z) {
            return std::min(x,16384-std::abs(v.center[0]-mx))==v.half[0] &&
                   std::min(z,16384-std::abs(v.center[2]-mz))==v.half[2];
        };
        if(!fits(half_x,half_z)) {
            if(!fits(half_z,half_x))return;
            std::swap(half_x,half_z);
        }
        // 800e1654 records just the nonempty upper cells strictly inside
        // the placement. The lower templates and approach ramps survive.
        for(int x:{mx-8192,mx+8192})for(int z:{mz-8192,mz+8192}) {
            if(std::abs(x-p[0])>=half_x || std::abs(z-p[2])>=half_z)continue;
            const int i=(x>>14)-r.x0,j=(z>>14)-r.z0;
            if(i>=0 && i<r.width && j>=0 && j<r.height && r.cells[j*r.width+i].upper.tile)
                removed_upper.insert({x>>14,z>>14});
        }
        return;
    }
}
RoadMap::Surface RoadMap::surface(int region,Point p) const {
    if (region<0 || std::size_t(region)>=regions.size()) return {};
    const auto& r=regions[region];
    const int x=(p[0]>>14)-r.x0,z=(p[2]>>14)-r.z0;
    if (x<0 || z<0 || x>=r.width || z>=r.height) return {};
    const auto& c=r.cells[z*r.width+x];
    const bool lower_road=c.lower.tile>=2 && c.lower.tile<=40;
    if (c.upper.tile && (removed_upper.empty() || !removed_upper.count({p[0]>>14,p[2]>>14})) &&
        (!lower_road || std::abs(p[1]-c.upper.height)<std::abs(p[1]-c.lower.height)))
        return c.upper;
    return c.lower;
}
int RoadMap::lane(Surface s,Point p,int candidate) const {
    int x=(p[0]>>12)&3,z=(p[2]>>12)&3;
    for (int i=0;i<s.rotation;++i) {
        const int next=3-z;
        z=x; x=next;
    }
    const int raw=lanes[s.tile][(4*x+z)*3+candidate];
    return (raw&0xcf)|((raw+s.rotation*16)&0x30);
}
int RoadMap::target_direction(Point target,Point p) {
    const int x=target[0]-p[0],z=target[2]-p[2];
    if (std::abs(x)>std::abs(z)) return (x>0?0x10:0x30)+(z>0?0:2);
    return (z>0?0:0x20)+(x>0?1:3);
}
namespace {
int result_heading(int d,bool exiting) {
    const int action=d&15;
    int offset=0;
    if (action==2 || action==6 || action==10 || action==11 || (!exiting && action==9)) offset=1;
    if (action==3 || action==7 || action>=12 || (!exiting && action==8)) offset=3;
    return ((d>>4)+offset)&3;
}
}
int RoadMap::exit_heading(int descriptor) { return result_heading(descriptor,true); }
RoadMap::Course RoadMap::course(int region,Point p,int desired,int heading) const {
    Course out{surface(region,p)};
    const int t=out.surface.tile;
    int best=0;
    if (t==18 || t==36 || t==37 || t==39 || t==40 || t==52) {
        int first=lane(out.surface,p,0);
        if (((first>>4)&3)==heading) {best=0x21;out.descriptor=first;}
    }
    auto score=[](int a,int b) {
        const int d=std::abs(a-b);
        return d<=2?3-d:d-1;
    };
    for (int i=0;i<3;++i) {
        const int d=lane(out.surface,p,i);
        if (!(d&15) || ((d>>4)&3)!=heading) continue;
        const int out_heading=result_heading(d,false);
        const int weight=16*score(out_heading,desired>>4)+score(out_heading,desired&15);
        if (weight>best) {out.descriptor=d;best=weight;}
    }
    if (!best) {out.missing=true;out.descriptor=heading*16+1;}
    return out;
}
RoadMap::Point RoadMap::advance(int region,Point p,int descriptor,int slope) const {
    // GP3DGR 800c12a0/800c1364. Forward and right are a full lane cell.
    constexpr int dx[]={0,1,0,-1}, dz[]={1,0,-1,0};
    const int h=(descriptor>>4)&3, r=(h+1)&3, action=descriptor&15;
    auto move=[&](int f,int side) {
        p[0]+=4096*(f*dx[h]+side*dx[r]);
        p[2]+=4096*(f*dz[h]+side*dz[r]);
    };
    if (action==6 || action==7) {
        const int side=action==6?1:-1;
        move(action==6?1:2,action==6?1:-2);
        for (int i=0;i<20;++i) {
            move(4,4*side);
            if ((lane(surface(region,p),p,0)&15)==1) break;
        }
    } else {
        constexpr int forward[]={0,1,1,2,3,3,0,0,2,2,2,3,4,5,6,0};
        constexpr int side[]={0,0,1,-2,2,-2,0,0,-1,1,2,3,-4,-5,-6,0};
        move(forward[action],side[action]);
        if (action==1 && (slope==1 || slope==-1)) p[1]+=1024*slope;
    }
    return p;
}

namespace {
RoadMap::Point grid_center(RoadMap::Point p) {
    p[0]=(p[0]&~4095)+2048;p[2]=(p[2]&~4095)+2048;
    return p;
}
constexpr int due_x[]={0,1,0,-1}, due_z[]={1,0,-1,0};
}
bool RoadDriver::begin(const RoadMap& map,int region,Point spawn,int angle,int profile_speed,int ride_height,int now) {
    if (profile_speed<=0 || profile_speed>0x100000) return false;
    position=grid_center(spawn);
    heading=((std::int16_t(angle)+0x12000)/16384)&3;
    auto surface=map.surface(region,position);
    bool placed=false;
    for (int i=0;i<3;++i)
        if ((map.lane(surface,position,i)&63)==(heading*16+1)) placed=true;
    if (!placed) return false;
    clearance=ride_height;
    position[1]=surface.height+clearance;
    yaw=std::int16_t(heading*16384);
    cruise=speed=profile_speed;
    interval=0x100000/cruise;
    const int velocity_scale=0x100000/interval;
    velocity={due_x[heading]*velocity_scale,0,due_z[heading]*velocity_scale};
    fraction={};
    bucket_position=position;bucket_clock=now;
    active=true;previous_clock=now;next_clock=now+interval;action=1;remaining=0;
    return true;
}
void RoadDriver::advance_clock(int now) {
    steering::advance_position(position,fraction,velocity,now-previous_clock);
    previous_clock=now;
}
bool RoadDriver::sample(const SteeringTables& tables,Point& next) {
    const int h=heading,r=(h+1)&3;
    yaw=std::int16_t(h*16384);
    auto offset=[&](int forward,int right) {
        next[0]+=forward*due_x[h]+right*due_x[r];
        next[2]+=forward*due_z[h]+right*due_z[r];
    };
    if (action==1) return true;
    if (action==24 || action==25) {
        // GP3DGR 800bef9c/800bf218: two arcs around a closed gate.
        const int half=action==24?2:5, radius=action==24?2048:6144;
        if (remaining==-1) remaining=2*half;
        const bool first=remaining>half;
        const int angle=(first?2*half+1-remaining:half-remaining)*(action==24?6553:2978);
        next=endpoint;
        for (int axis:{0,2}) {
            const int f=axis==0?due_x[h]:due_z[h], side=axis==0?due_x[r]:due_z[r];
            const int cosine=(first?-side:-f)*radius;
            const int sine=(first?-f:side)*radius;
            next[axis]-=side*radius;
            next[axis]+=int((std::int64_t(cosine)*tables.cosine(angle))>>14);
            next[axis]+=int((std::int64_t(sine)*tables.sine(angle))>>14);
        }
        yaw=std::int16_t(h*16384+(first?-32768:16384)-angle);
        return true;
    }
    if (action==16 || action==8 || action==9) {
        if (remaining==-1) {
            remaining=3;
            if (action==16) {offset(4096,0);endpoint=next;}
        }
        next=endpoint;
        const int side=action==8?1:action==9?-1:0;
        offset(-2048*remaining,1024*remaining*side);
        if (action==16) {
            const int extra=(speed+1000-cruise)/(remaining+1);
            speed=std::max(1500,extra*remaining-1000+cruise);
        } else yaw=std::int16_t(yaw-side*4096);
        return true;
    }
    // 800c0018 and 800c0190 sample their quarter-circle with the resident
    // signed Q14 trig tables. Each lane radius has its own angular increment.
    int radius,steps,angle;
    switch (action) {
        case 2: radius=1;steps=6;angle=0xaaa;break;
        case 3: radius=2;steps=10;angle=0x666;break;
        case 10: radius=2;steps=12;angle=0x555;break;
        case 11: radius=3;steps=14;angle=0x492;break;
        case 12: radius=4;steps=16;angle=0x400;break;
        case 13: radius=5;steps=18;angle=0x38e;break;
        case 14: radius=6;steps=20;angle=0x333;break;
        default:return false;
    }
    if (remaining==-1) remaining=steps-1;
    const bool right=action==2 || action==10 || action==11;
    const int sign=right?1:-1;
    const int a=(steps-remaining)*angle;
    next=endpoint;
    const int extent=radius*4096;
    const auto mul=[](int a,int b) {return int(std::int64_t(a)*b>>14);};
    // Each original 80021410 multiplies the signed world component before
    // shifting. Floor rounding differs by one between inverse orientations.
    for (int axis:{0,2}) {
        const int f=axis==0?due_x[h]:due_z[h], sideways=axis==0?due_x[r]:due_z[r];
        next[axis]+=sideways*sign*extent+mul(-f*extent,tables.cosine(a))+
                    mul(-sideways*sign*extent,tables.sine(a));
    }
    yaw=std::int16_t(yaw+sign*(a-16384));
    return true;
}
bool RoadDriver::plan(const SteeringTables& tables,int region,Point target,int target_speed,RoadOrder order,const RoadTraffic* traffic) {
    const auto& map=tables.roads;
    // 800bcb28, 800bcf80. Orders 4 and 16 release a wait and bypass
    // red lights. They still use lane selection and yield to other cars.
    const bool fast=order==RoadOrder::fast || order==RoadOrder::catch_up;
    int lane_request=0;
    Point next=endpoint;
    if(traffic && traffic->signals) {
        if(fast && signal) {
            traffic->signals->release(*this);
            if(action==17 || action==19)action=1;
        }
        traffic->signals->approach(map,*this);
    }
    if(action==17)action=19;
    if (action==1 || action==19) {
        const int desired=traffic?traffic->direction(target,position):map.target_direction(target,position);
        const auto choice=map.course(region,position,desired,heading);
        if (choice.missing && !flying) {
            // GP3DGR 800bced4 calls 800bbafc before queuing removal.
            // Keep this distinct from an unsupported interpolation action.
            action=lost_lane;
            return false;
        }
        if(!fast && !flying && traffic && traffic->signals && (action==19 || (choice.descriptor&64))) {
            if(!traffic->signals->enter(map,*this))return true;
        }
        const int tile=choice.surface.tile, desc=choice.descriptor, step=desc&15;
        const bool gate_tile=tile==33 || tile==34;
        // 800c4dc4: a gate tile without a matching gate sends both kinds
        // of vehicle back. Only civilians also turn at a closed gate.
        bool gate_turn=false;
        if(gate_tile && action==1) {
            if(ambient)gate_turn=!traffic || !traffic->civilian_gate_pass(*this);
            else if(traffic) {
                const auto destination=traffic->gate_region(*this);
                if(!destination)gate_turn=true;
                else if(*destination>=0 && std::size_t(*destination)<map.regions.size())
                    this->region=region=*destination;
            }
        }
        if(gate_turn) {
            action=tile==33?25:24;remaining=-1;
            const int left=((desc>>4)+3)&3,extent=tile==33?12288:4096;
            next=position;next[0]+=due_x[left]*extent;next[2]+=due_z[left]*extent;
            endpoint=next;heading=(heading+2)&3;
        } else {
            // PAL 800bd4fc skips the lateral clearance request for flyers.
            // They still follow the lane change in the road descriptor.
            if(!flying) {
                if((desc&128) && (ambient || heading==0))lane_request=3;
                if((step==8 || step==9) && (tile==18 || tile==36 || tile==37 || tile==39 || tile==40 || tile==52))
                    lane_request=step-7;
            }
            heading=RoadMap::exit_heading(desc);
            int slope=0;
            if (tile==56) slope=heading==choice.surface.rotation?1:-1;
            else if (tile==57) slope=-1;
            else if (tile==58) slope=1;
            next=grid_center(map.advance(region,position,desc,slope));
            if (!slope && !choice.missing) next[1]=choice.surface.height+clearance;
            endpoint=next;
            if (step==1) {
                const int second=map.course(region,next,desired,heading).descriptor;
                if ((second&0x4f)==1) {
                    const auto look=map.advance(region,next,second,0);
                    const int third=map.course(region,look,desired,heading).descriptor;
                    if (fast || (third&0x4f)==1) {
                        if (speed<cruise) speed+=500;
                        if (speed<cruise-1000) speed=std::max(1500,cruise-1000);
                    } else if (!slope) {action=16;remaining=-1;}
                }
            } else {
                action=step;remaining=-1;
                if (!fast && (step==8 || step==9 || step==11 || step==12 || step==13 || step==14)) {
                    // PAL 800bd4cc only applies the minimum when increasing a
                    // speed below cruise-1000. Slow lane changes retain speed.
                    if (speed<cruise-1000) speed=std::max(1500,cruise-1000);
                } else if (!fast) speed=std::max(1500,cruise-1000);
            }
        }
    } else if (--remaining==0) {
        action=1;remaining=-1;
    }
    if(traffic && lane_request) {
        const int decision=traffic->overtake(tables,*this,lane_request);
        if(decision) {action=decision==2?8:decision==4?9:1;remaining=-1;}
        next=grid_center(map.advance(region,position,heading*16+action,0));
        const auto surface=map.surface(region,position);
        if(surface.tile<56 || surface.tile>58)next[1]=surface.height+clearance;
        endpoint=next;
    }
    if (!sample(tables,next)) return false;
    if ((order==RoadOrder::patrol || order==RoadOrder::catch_up) && target_speed>=0) {
        // 800bd830: escorts can exceed their own cruise speed.
        if(speed<target_speed)speed+=1000;
        speed=std::min({speed,target_speed,cruise*4/3});
    }
    if (order==RoadOrder::attack && target_speed>=0 && std::abs(position[0]-target[0])<=15999 &&
        std::abs(position[2]-target[2])<=15999 &&
        (std::abs(position[0]-target[0])>8000 || std::abs(position[2]-target[2])>8000)) {
        if (speed<target_speed) speed+=500;
        speed=std::min({speed,target_speed,cruise});
    }
    if(!traffic || !lane_request) {
        speed=std::max(1500,speed);
        if(traffic && !flying) {
            const auto* next_vehicle=traffic->ahead(tables,*this,target);
            following=next_vehicle?next_vehicle->id:-1;
            if(next_vehicle)speed=traffic->yield_speed(speed,*next_vehicle,position);
        }
    }
    // 800bda1c..800bdaac stops an idle scripted vehicle only after
    // route selection and the search for a vehicle ahead.
    if(traffic && traffic->idle_seed)speed=0;
    if(!speed) {interval=120;++remaining;velocity={};return true;}
    Point delta;
    for (int i=0;i<3;++i) delta[i]=next[i]-position[i];
    const int dist=steering::length(tables,delta);
    interval=dist*256/speed;
    if (!interval) {interval=16;return true;}
    const int rate=dist*256/interval;
    for (int i=0;i<3;++i) velocity[i]=int(std::int64_t(delta[i])*rate/dist);
    return true;
}
}
