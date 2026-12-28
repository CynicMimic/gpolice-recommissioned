#include "steering_traffic.hpp"
#include "steering.hpp"

#include <algorithm>
#include <cstdlib>

namespace woj::mission {
const RoadPeer* RoadTraffic::nearby_target(Point position,int rings) const {
    // GP3DGR 800c4928/800c4aa8: first registry member in concentric cells.
    const int x=position[0]>>14,z=position[2]>>14;
    auto cell=[&](int dx,int dz)->const RoadPeer* {
        for(const auto& peer:peers)
            if(peer.id!=self && (peer.bucket_position[0]>>14)==x+dx &&
                (peer.bucket_position[2]>>14)==z+dz)return &peer;
        return nullptr;
    };
    for(int ring=0;ring<rings;++ring) {
        for(int dx=-ring;dx<=ring;++dx)if(auto p=cell(dx,-ring))return p;
        if(!ring)continue;
        for(int dx=-ring;dx<=ring;++dx)if(auto p=cell(dx,ring))return p;
        for(int dz=1-ring;dz<ring;++dz)if(auto p=cell(-ring,dz))return p;
        for(int dz=1-ring;dz<ring;++dz)if(auto p=cell(ring,dz))return p;
    }
    return nullptr;
}
bool RoadTraffic::civilian_gate_pass(const RoadDriver& driver) const {
    const auto* gate=approaching_gate(driver);
    return gate && gate->open;
}
const RoadTraffic::Gate* RoadTraffic::approaching_gate(const RoadDriver& driver) const {
    const int axis=(driver.heading&1)?0:2;
    const int offset=driver.heading>=2?-327680:327680;
    for(const auto& gate:gates) {
        if(gate.heading!=driver.heading)continue;
        bool inside=true;
        for(int i=0;i<3;++i) {
            const auto d=std::int64_t(gate.center[i])-driver.position[i]-(i==1?1000:0);
            const auto shift=i==axis?offset:0;
            if(std::abs(d-shift)>gate.half[i]+(i==axis?327680:0))inside=false;
        }
        if(inside)return &gate;
    }
    return nullptr;
}
std::optional<int> RoadTraffic::gate_region(const RoadDriver& driver) const {
    // GP3DGR 800c4b4c extends the search along the direction of travel.
    // A mission vehicle changes region only inside the original box.
    const auto* gate=approaching_gate(driver);
    if(!gate)return std::nullopt;
    const int axis=(driver.heading&1)?0:2;
    if(std::abs(std::int64_t(gate->center[axis])-driver.position[axis])<=gate->half[axis])
        return gate->destination;
    return driver.region;
}
namespace {
using Point=RoadMap::Point;
Point delta(Point p,Point base) { return {p[0]-base[0],0,p[2]-base[2]}; }
int norm(Point p) {
    const int x=std::abs(p[0]),z=std::abs(p[2]);
    return std::max(x,z)+(std::min(x,z)>>1);
}
int dot(Point a,Point b) {
    return std::int32_t(unsigned(a[0])*b[0]+unsigned(a[2])*b[2]);
}
Point offset(Point p,int h,int steps) {
    constexpr int x[]={0,4096,0,-4096},z[]={4096,0,-4096,0};
    p[0]+=x[h&3]*steps;p[2]+=z[h&3]*steps;
    return p;
}
}
std::array<int,2> StreetSignals::cell(const RoadMap& map,int region,Point p) {
    const auto surface=map.surface(region,p);
    std::array<int,2> cell{p[0]/16384,p[2]/16384};
    const auto& header=map.junctions[surface.tile];
    if(header[0] || header[1]) {
        const int orientation=(header[2]+surface.rotation)&3;
        if(orientation==1 || orientation==2)--cell[0];
        if(orientation==2 || orientation==3)++cell[1];
    }
    return cell;
}
void StreetSignals::acquire(const RoadMap& map,RoadDriver& d,Point p,bool approaching) {
    const auto key=cell(map,d.region,p);
    const int height=d.endpoint[1];
    auto it=std::find_if(active.rbegin(),active.rend(),[&](const auto& item) {
        const auto& sig=item.second;
        return sig.cell==key && std::abs(sig.height-height)<5500;
    });
    if(it!=active.rend())d.signal=it->first;
    else {
        d.signal=++serial;
        auto& sig=active[d.signal];
        sig.cell=key;sig.height=height;
        sig.phase=(4+d.heading-(d.previous_clock%40000)/10000)&3;
    }
    auto& sig=active.at(d.signal);
    ++sig.total[d.heading];
    if(!d.ambient)++sig.scripted[d.heading];
    d.signal_direction=d.heading;d.approaching=approaching;
}
void StreetSignals::release(RoadDriver& d) {
    if(d.signal) {
        auto it=active.find(d.signal);
        if(it!=active.end()) {
            auto& sig=it->second;
            --sig.total[d.signal_direction];
            if(!d.ambient)--sig.scripted[d.signal_direction];
            if(sig.total==std::array<int,4>{})active.erase(it);
        }
    }
    d.signal=0;d.signal_direction=5;d.approaching=false;d.admitted=false;
}
void StreetSignals::approach(const RoadMap& map,RoadDriver& d) {
    auto marked=[](int tile) {
        return tile==6 || tile==7 || tile==19 || (tile>=26 && tile<=29) || tile==54 || tile==55;
    };
    if(!d.ambient && !d.signal && !marked(map.surface(d.region,d.position).tile)) {
        auto ahead=offset(d.position,d.heading,4);
        if(marked(map.surface(d.region,ahead).tile))acquire(map,d,ahead,true);
    }
    if(d.signal && ((d.approaching && d.signal_direction!=d.heading) ||
       (!d.approaching && active.at(d.signal).cell!=cell(map,d.region,d.position))))release(d);
}
bool StreetSignals::enter(const RoadMap& map,RoadDriver& d) {
    if(d.approaching)release(d);
    if(!d.signal)acquire(map,d,d.position,false);
    auto& sig=active.at(d.signal);
    const int cycle=(d.previous_clock%40000)/10000;
    int green=(cycle+sig.phase)&3;
    if(d.action==19) {
        for(int i=0;i<4 && !sig.scripted[green];++i) {
            sig.phase=(sig.phase+1)&3;green=(cycle+sig.phase)&3;
        }
        while(!sig.total[green]) {
            sig.phase=(sig.phase+1)&3;green=(cycle+sig.phase)&3;
        }
    }
    if(green==d.heading) {d.action=1;d.admitted=true;return true;}
    d.interval=(d.previous_clock/10000+1)*10000-d.previous_clock;
    d.action=17;d.speed=0;d.velocity={};return false;
}
const RoadPeer* RoadTraffic::candidate(const SteeringTables& t,Point from,Point to,int heading,int curve) const {
    // GP3DGR 800c2748/800c2b44 visit X cells first, then advance along Z.
    auto ray=delta(to,from);
    auto direction=steering::normalized(t,ray);
    Point center{},end_dir{};
    int angle_limit=0;
    if(curve) {
        center=offset(to,(heading+(curve>3?2:0)+1)&3,curve);
        end_dir=steering::normalized(t,delta(to,center));
        angle_limit=dot(steering::normalized(t,delta(from,center)),end_dir)>>14;
    }
    const RoadPeer* best=nullptr;
    int best_dist=32768;
    const int end_x=to[0]/16384,end_z=to[2]/16384;
    int x=from[0]/16384,z=from[2]/16384;
    for(;;) {
        for(const auto& peer:peers) {
            if(peer.id==self || (peer.bucket_position[0]>>14)!=x || (peer.bucket_position[2]>>14)!=z)
                continue;
            if(std::abs(from[1]-peer.bucket_position[1])>5499 &&
               std::abs(to[1]-peer.bucket_position[1])>5499)continue;
            const auto relative=delta(peer.position,from);
            if(curve) {
                const auto radial=delta(peer.position,center);
                const int radius=steering::length(t,radial);
                if(std::abs(radius-curve*4096)>2048 ||
                   (dot(steering::normalized(t,radial),end_dir)>>14)<angle_limit)continue;
            } else {
                auto facing=steering::normalized(t,peer.velocity);
                if(!facing[0] && !facing[2])facing=peer.forward;
                if((dot(direction,facing)>>14)<=9584 || dot(ray,relative)<0 || dot(ray,delta(peer.position,to))>0)
                    continue;
                const int side=int((std::int64_t(relative[0])*(-direction[2]))>>14)
                              +int((std::int64_t(relative[2])*direction[0])>>14);
                if(std::abs(side)>2048)continue;
            }
            const int distance=norm(relative);
            if(distance<best_dist) {best_dist=distance;best=&peer;}
        }
        if(x!=end_x)x+=x<end_x?1:-1;
        else if(z!=end_z)z+=z<end_z?1:-1;
        else break;
    }
    return best;
}
int RoadTraffic::yield_speed(int previous,const RoadPeer& peer,Point from) {
    const int dist=norm(delta(peer.position,from));
    int speed=previous;
    if(dist<12288)speed=std::min(speed,peer.speed/2);
    else if(peer.speed)speed=std::min(speed,peer.speed);
    return speed<250?0:speed;
}
int RoadTraffic::direction(Point target,Point position) const {
    return idle_seed?(steering::next_random(*idle_seed)%4)*16:RoadMap::target_direction(target,position);
}
const RoadPeer* RoadTraffic::ahead(const SteeringTables& t,const RoadDriver& d,Point target) const {
    auto from=d.position,to=d.endpoint;
    int action=d.action,heading=d.heading,range=0;
    for(;;) {
        const int segment=norm(delta(to,from));
        if(!segment)return nullptr;
        range+=segment;
        const int curve=action>=10 && action<=14?action-8:0;
        if(const auto* peer=candidate(t,from,to,heading,curve))return peer->following==self?nullptr:peer;
        from=to;from[0]=(from[0]&~4095)+2048;from[2]=(from[2]&~4095)+2048;
        const int desired=direction(target,d.position);
        const int descriptor=t.roads.course(d.region,from,desired,heading).descriptor;
        action=descriptor&15;heading=RoadMap::exit_heading(descriptor);
        to=t.roads.advance(d.region,to,descriptor,0);
        if(range>=16384)return nullptr;
    }
}
int RoadTraffic::overtake(const SteeringTables& t,RoadDriver& d,int request) const {
    const Point pos=d.position;
    const int h=d.heading,left=(h+3)&3,right=(h+1)&3;
    const auto find=[&](int a,int b,int side,int step) {
        auto origin=offset(pos,side,step);
        return candidate(t,offset(origin,h,a),offset(origin,h,b),h,0);
    };
    if(request!=3) {
        if(!find(-2,6,request==1?left:right,1))return request==1?2:4;
        if(const auto* front=find(0,4,h,0))d.speed=yield_speed(d.speed,*front,pos);
        return 1;
    }
    const auto* front=find(0,6,h,0);
    if(!front || d.cruise<=front->speed)return 1;
    int n=0;
    Point lateral=pos;
    do {lateral=offset(lateral,left,1);++n;}
    while(lateral[0]/16384==pos[0]/16384 && lateral[2]/16384==pos[2]/16384);
    const int directions=n==1?4:n==2?6:n==3?2:n;
    const RoadPeer* blocking=nullptr;
    int result=0;
    for(auto [mask,side]:{std::pair<int,int>{2,left},{4,right}}) {
        if(!(directions&mask))continue;
        const auto* fore=find(0,6,side,1);
        const auto* rear=find(-2,0,side,1);
        if((!fore || fore->speed>=d.speed) && (!rear || rear->speed<=d.speed)) {
            result=mask;break;
        }
        result=1;blocking=front;
    }
    d.speed=blocking?yield_speed(d.speed,*blocking,pos):d.cruise;
    return result;
}
}
