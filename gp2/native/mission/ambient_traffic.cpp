#include "ambient_traffic.hpp"
#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <string>

namespace woj::mission {
AmbientTraffic AmbientTraffic::load(const std::filesystem::path& file) {
    AmbientTraffic result;
    std::ifstream in(file,std::ios::binary);
    if(!in)return result;
    char magic[8];
    if(!in.read(magic,8) || std::string(magic,8)!=std::string("WOJCIV2\0",8))
        throw std::runtime_error("Invalid urban traffic cache");
    auto byte=[&] {
        int x=in.get();
        if(x==EOF)throw std::runtime_error("Truncated urban traffic cache");
        return x;
    };
    auto word=[&] {
        unsigned v=0;for(int i=0;i<4;++i)v|=unsigned(byte())<<(i*8);
        return std::int32_t(v);
    };
    for(auto& n:result.capacity)n=word();
    const int count=word();
    if(count<1 || count>64 || result.capacity[0]<0 || result.capacity[1]<0 ||
       result.capacity[0]+result.capacity[1]>128)throw std::runtime_error("Invalid urban traffic capacity");
    result.density.resize(count);for(auto& d:result.density)d=byte();
    for(auto& n:result.tile_order)n=byte();
    for(auto& p:result.profiles) {
        p.model=word();p.cft=word();p.cruise=word();p.clearance=word();p.hull=word();
        for(auto& h:p.half)h=word();
        p.contact=word();
    }
    if(in.peek()!=EOF)throw std::runtime_error("Trailing urban traffic cache bytes");
    return result;
}
std::vector<unsigned char> AmbientTraffic::tile_order_for(int width) {
    // Fisher-Yates with a fixed xorshift32 seed: the same table every launch,
    // scattered like the disc's 17-entry one (no neighbouring runs).
    std::vector<unsigned char> order(std::size_t(std::clamp(width,1,255)));
    for(std::size_t i=0;i<order.size();++i)order[i]=static_cast<unsigned char>(i);
    std::uint32_t state=0x9e3779b9u;
    for(std::size_t i=order.size();i>1;--i) {
        state^=state<<13;state^=state>>17;state^=state<<5;
        std::swap(order[i-1],order[state%i]);
    }
    return order;
}
int AmbientTraffic::reschedule(int time,unsigned& seed) {return time+steering::next_random(seed)%1000;}
void AmbientTraffic::start(unsigned& seed,int now) {
    slots.clear();population={};
    for(int i=0;i<capacity[0]+capacity[1];++i) {
        Slot s;
        s.flying=i>capacity[0];
        s.wake=reschedule(now+4500,seed);
        s.schedule_order=slots.size()+1;
        slots.push_back(s);
    }
}
int AmbientTraffic::limit(int region,bool flying,bool recycle) const {
    if(region<0 || std::size_t(region)>=density.size())return 0;
    const int flags=density[region];
    if(flags & (flying?2:1))return 0;
    const int scale=recycle?6:4;
    return capacity[int(flying)]*(scale-((flags>>5)&3))/scale;
}
bool AmbientTraffic::cell(const RoadMap& roads,int region,Point p,const std::vector<Point>& occupied,
                         unsigned& seed,Point& output) const {
    const auto surface=roads.surface(region,p);
    int x,z;
    switch(surface.tile) {
    case 2:case 18:case 35:case 36:case 37:case 38:case 39:case 40:case 51:case 52:
        x=steering::next_random(seed)%2+1;
        z=steering::next_random(seed)%2+1;
        break;
    case 3: {
        constexpr int cross_x[]={3,1,0,1},cross_z[]={1,0,1,3};
        x=cross_x[surface.rotation];z=cross_z[surface.rotation];break;
    }
    default:return false;
    }
    auto subcell=[](int v) {return ((v/4096-int(v<0))%4+4)%4;};
    p[0]+=(x-subcell(p[0]))*4096;
    p[2]+=(z-subcell(p[2]))*4096;
    if(std::any_of(occupied.begin(),occupied.end(),[&](Point peer) {
        return p[0]/16384==peer[0]/16384 && p[2]/16384==peer[2]/16384;
    }))return false;
    output=p;return true;
}
bool AmbientTraffic::find(const SteeringTables& t,int region,View v,const std::vector<Point>& occupied,
                          unsigned& seed,Point& output) const {
    if(!v.active)return false;
    v.eye[0]=(v.eye[0]&~4095)+2048;v.eye[2]=(v.eye[2]&~4095)+2048;
    // PAL: 17 tiles through the disc's order. ExtendCivilianRange: a wider grid.
    const bool wide=v.order && v.order->size()==std::size_t(2*v.radius+1);
    const int width=wide?2*v.radius+1:17,radius=wide?v.radius:8;
    auto order=[&](int i){return int(wide?(*v.order)[std::size_t(i)]:tile_order[std::size_t(i)]);};
    int x=steering::next_random(seed)%width,z=steering::next_random(seed)%width;
    for(int i=0;i<30;++i) {
        if(i%width==0)x=(x+1)%width;
        x=(x+1)%width;z=(z+1)%width;
        Point p{(v.eye[0]/16384-radius+order(x))*16384+8192,0,
                (v.eye[2]/16384-radius+order(z))*16384+8192};
        Point delta{p[0]-v.eye[0],-v.eye[1],p[2]-v.eye[2]};
        const int distance=steering::length(t,delta);
        if(distance<=(wide?v.suppress:100000)) {
            if(distance<=10000 && !v.alternate)continue;
            const auto direction=steering::normalized(t,delta);
            int dot=0;for(int j=0;j<3;++j)dot+=direction[j]*v.nose[j];
            if((dot>>14)>=v.cone)continue;
        }
        if(cell(t.roads,region,p,occupied,seed,output))return true;
    }
    return false;
}
void AmbientTraffic::place(Slot& s,const RoadMap& map,int region,Point p,int now,unsigned& seed) const {
    s.row=(steering::next_random(seed)/7)%(s.flying?7:10)+(s.flying?10:0);
    const auto& profile=profiles[s.row];
    s.model=profile.model;s.hull=profile.hull;s.last_player_contact=s.player_contact_due=-1;
    p[0]=(p[0]&~4095)+2048;p[2]=(p[2]&~4095)+2048;
    const auto surface=map.surface(region,p);
    auto& d=s.road;d={};d.region=region;d.ambient=true;d.flying=s.flying;
    d.heading=(map.lane(surface,p,0)>>4)&3;d.yaw=std::int16_t(d.heading*16384);
    d.speed=d.cruise=profile.cruise;d.interval=d.cruise?1048576/d.cruise:1048576;
    const int speed=d.interval?1048576/d.interval:1048576;
    constexpr int dx[]={0,1,0,-1},dz[]={1,0,-1,0};
    for(int i=0;i<3;++i)if((map.lane(surface,p,i)&63)==d.heading*16+1) {
        d.velocity={dx[d.heading]*speed,0,dz[d.heading]*speed};break;
    }
    auto coordinate=[&] {
        int n=steering::next_random(seed)%80;return (n<=40?n-80:n)*16384;
    };
    s.destination[0]=coordinate();s.destination[2]=coordinate();
    d.clearance=s.flying?profile.clearance+steering::next_random(seed)%65000+16000:
                profile.clearance<10?100:profile.clearance;
    p[1]=surface.height+d.clearance;
    d.position=d.bucket_position=p;d.bucket_clock=now;
    d.active=true;d.previous_clock=now;d.next_clock=now+d.interval;
    s.wake=d.next_clock;
}
}
