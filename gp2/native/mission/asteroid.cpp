#include "asteroid.hpp"
#include "collision.hpp"
#include <algorithm>
#include <cstdlib>

namespace woj::mission {
using steering::Matrix;
using steering::Vector;
namespace {
constexpr int models[]={0,4362,4364,4366,4368,4369,4305,4352,4359};
constexpr int radii[]={0,0xc84d8,0x19b1d0,0x172c9e,0x2a756,0x2f4a4,4000440,5563920,0x50650e};
constexpr unsigned short pack(int r,int g,int b) {return 32768+(r>>3)*1024+(g>>3)*32+(b>>3);}
constexpr unsigned short tints[]={pack(143,144,121),pack(110,111,90),pack(127,127,106),pack(148,133,97),
                                  pack(117,108,67),pack(98,90,67),pack(80,81,60),pack(87,78,37)};
int population(const std::vector<Asteroid>& objects) {
    return std::count_if(objects.begin(),objects.end(),[](const Asteroid& a){return !a.fragment;});
}
}
unsigned short Asteroids::scripted_tint(unsigned index) {return tints[index%3];}
Vector Asteroids::reposition(const SteeringTables& t,const AsteroidPlayer& p,unsigned& seed) {
    auto basis=p.accelerating?steering::direction_basis(t,p.velocity):p.matrix;
    auto rnd=[&]{return steering::next_random(seed);};
    int pitch,yaw;
    if((rnd()&31)==0) {pitch=500-rnd()%1000;yaw=500-rnd()%1000;}
    else if((rnd()&31)<16) {pitch=4500-rnd()%9000;yaw=3500-rnd()%7000;}
    else {pitch=16000-rnd()%32000;yaw=16000-rnd()%32000;}
    // 80021bb4 rotates the up/nose rows, then 80022074 rotates right/nose.
    const int sp=t.sine(pitch),cp=t.cosine(pitch),sy=t.sine(yaw),cy=t.cosine(yaw);
    Vector pos=p.position;
    for(int k=0;k<3;++k) {
        const int forward=(-basis[3+k]*sp+basis[6+k]*cp)>>14;
        const int final=(basis[k]*sy+forward*cy)>>14;
        pos[k]+=int((std::int64_t(final)*300000)>>14);
    }
    return pos;
}
Asteroid Asteroids::make(const SteeringTables& t,const AsteroidPlayer& p,unsigned& seed,int now,
                         int ordinal,bool directional,const Asteroid* parent) {
    auto rnd=[&]{return steering::next_random(seed);};
    Asteroid a;
    a.id=first_id+serial_++;
    if(parent) a.position=parent->position;
    else if(directional) a.position=reposition(t,p,seed);
    else for(int k=0;k<3;++k) a.position[k]=p.position[k]+(rnd()%2000-1000)*150;
    if(parent) {
        a.fragment=true;
        const int type=rnd()%3;
        a.kind=type?type+3:parent->kind;
        a.scale=type?(parent->kind>=6?2256+rnd()%1000:256+rnd()%30):
                     (std::uint16_t(parent->scale)>>2)-25+rnd()%75;
        if(!a.scale)a.scale=256;
        a.tint=parent->tint;
    } else {
        const int type=rnd()%20;
        a.kind=type<10?1:type<15?2:3;
        a.scale=206+rnd()%200;
        a.tint=tints[tint_];tint_=(tint_+1)%8;
    }
    a.model=models[a.kind];
    a.angle_clock=a.position_clock=now;
    if(p.world)a.sector=p.world->orbital_region(a.position);
    // Original MIPS multiplication wraps before signed division toward zero.
    a.half=std::int32_t(std::uint32_t(a.scale)*std::uint32_t(radii[a.kind]))/65536;
    a.scale=std::uint16_t(a.scale);
    const int roll=rnd()%8192,pitch=rnd()%8192,yaw=rnd()%8192;
    a.basis=steering::euler(t,roll,pitch,yaw);
    Vector local;
    const int bound=parent?(a.kind>=6?18000:6000):2100;
    for(auto& n:local)n=rnd()%(2*bound)-bound;
    for(int k=0;k<3;++k) {
        a.velocity[k]=p.drift[k];
        for(int i=0;i<3;++i)a.velocity[k]+=(local[i]*a.basis[3*i+k])>>14;
    }
    for(int& n:a.angle)n=rnd();
    const int pitch_speed=1000+rnd()%8000,roll_speed=1000+rnd()%8000;
    const int spin_scale=parent?(a.kind<4?2:7):1;
    a.spin={pitch_speed*spin_scale/1024,0,roll_speed*spin_scale/1024};
    a.next=now+(parent?2000:1000+ordinal*1000/std::max(1,requested_));
    return a;
}
int Asteroids::spawn_scripted(const SteeringTables& t,const AsteroidPlayer& p,unsigned& seed,
                              int count,int now,Vector position,unsigned short tint,int scale) {
    Asteroid parent;parent.kind=8;parent.position=position;parent.tint=tint;parent.scale=std::uint16_t(scale);
    int emitted=0;
    for(int i=0;i<count && int(actors.size())-population(actors)<10;++i) {
        auto a=make(t,p,seed,now,0,false,&parent);
        if(now<clock_) {
            steering::advance_position(a.position,a.fraction,a.velocity,clock_-now);
            a.position_clock=clock_;
        }
        actors.push_back(a);++emitted;
    }
    return emitted;
}
void Asteroids::command(const SteeringTables& t,const AsteroidPlayer& p,unsigned& seed,int count) {
    requested_=count;
    const int active=population(actors);
    for(int i=0;i<count-active;++i) actors.push_back(make(t,p,seed,clock_,i,active>0,nullptr));
}
bool Asteroids::in_view(const AsteroidPlayer& p,const Asteroid& a,int base_scale) {
    if(p.world && a.sector!=INT32_MAX) {
        const auto& sector=p.world->orbital_sectors.at(a.sector);
        Vector center{};
        for(int k=0;k<3;++k)
            for(int j=0;j<3;++j)center[k]+=int((std::int64_t(sector[j]-p.view.eye[j])*p.view_basis[3*k+j])>>14);
        const auto [x,y,z]=center;
        const auto plane=[](int z,int side,int a,int b) {
            return ((std::int64_t(z)*a)>>14)+((std::int64_t(std::abs(side))*b)>>14);
        };
        if(z<5-sector[3] || z>20000000+sector[3] || plane(z,y,-4733,15718)>=sector[3] ||
           plane(z,x,p.sector_a,p.sector_b)>=sector[3])return false;
    }
    // GP3DSP 800d06bc right-shifts all three components together before loading
    // the GTE vertex registers. Read MAC1..3, prior to IR saturation.
    Vector delta{};
    int largest=0;
    for(int i=0;i<3;++i) {
        delta[i]=a.position[i]-p.view.eye[i];
        largest=std::max(largest,std::abs(delta[i]));
    }
    int shift=4;
    for(;largest>0x7fee0;largest>>=1)++shift;
    Vector projected{};
    for(int i=0;i<3;++i) {
        std::int64_t dot=0;
        for(int j=0;j<3;++j)dot+=std::int64_t(p.view.projection[3*i+j])*(delta[j]>>shift);
        projected[i]=int((dot>>12)*(1<<shift));
    }
    const int radius=base_scale*0x125c>>8;
    const int depth=(radius*p.view.depth_scale)>>14;
    const int lateral=(radius*0x2d3e>>14)*2;
    return projected[2]>=-depth && projected[2]<=p.view.far_depth+depth &&
           projected[2]>=std::abs(projected[0])-lateral && projected[2]>=std::abs(projected[1])-lateral;
}
void Asteroids::step(const SteeringTables& t,const AsteroidPlayer& p,unsigned& seed,int now) {
    if(now<=clock_)return;
    // AsterAI registers distinct initial deadlines and then wakes every 2500 ticks.
    // Process in deadline order so recycling advances the shared RNG in retail order.
    for(;;) {
        auto it=std::min_element(actors.begin(),actors.end(),[](const auto& a,const auto& b){return a.next<b.next;});
        if(it==actors.end() || it->next>now)break;
        const int until=it->next;
        for(auto& a:actors)if(until>a.position_clock) {
            steering::advance_position(a.position,a.fraction,a.velocity,until-a.position_clock);
            a.position_clock=until;
        }
        clock_=until;
        if(it->fragment) {
            if(it->visible)it->next+=1500;
            else actors.erase(it);
            continue;
        }
        Vector delta;
        for(int k=0;k<3;++k)delta[k]=it->position[k]-p.position[k];
        if(steering::distance(delta)>450000) {
            if(population(actors)>requested_ && steering::next_random(seed)%3==0) {
                actors.erase(it);continue;
            }
            it->position=reposition(t,p,seed);it->fraction={};
            if(p.world && !p.world->in_orbital_sector(it->sector,it->position))
                it->sector=p.world->orbital_region(it->position);
        }
        it->next+=2500;
    }
    for(auto& a:actors) {
        if(now>a.position_clock) {
            steering::advance_position(a.position,a.fraction,a.velocity,now-a.position_clock);
            a.position_clock=now;
        }
        // The effect compositor only runs flagged visible objects. When a rock
        // comes back into view its angle clock catches up in a single update.
        if(a.visible) {
            for(int k=0;k<3;++k)a.angle[k]=std::uint16_t(a.angle[k]+(now-a.angle_clock)*a.spin[k]);
            a.basis=steering::euler(t,a.angle[2],a.angle[0],a.angle[1]);
            a.angle_clock=now;
        }
        if(model_scales)a.visible=in_view(p,a,model_scales->at(a.model));
    }
    clock_=now;
}
bool Asteroids::damage(const SteeringTables& t,const AsteroidPlayer& p,unsigned& seed,int id,int amount) {
    auto it=std::find_if(actors.begin(),actors.end(),[&](const auto& a){return a.id==id;});
    if(it==actors.end())return false;
    it->health-=amount*(it->fragment?2:1);
    if(it->health>=0)return false;
    const auto parent=*it;
    actors.erase(it);
    if(parent.fragment)return false;
    // 80062710 selects the two explosion appearance parameters before fracture.
    steering::next_random(seed);
    steering::next_random(seed);
    const int pieces=steering::next_random(seed)%3+6;
    for(int i=0;i<pieces && int(actors.size())-population(actors)<10;++i)
        actors.push_back(make(t,p,seed,clock_,0,false,&parent));
    const int ordinal=steering::next_random(seed)%8;
    actors.push_back(make(t,p,seed,clock_,ordinal,true,nullptr));
    return true;
}
void Asteroids::touch(const SteeringTables& t,AsteroidPlayer& p,int id,int contact_clock) {
    auto it=std::find_if(actors.begin(),actors.end(),[&](const auto& a){return a.id==id;});
    if(it==actors.end())return;
    if(it->fragment) {actors.erase(it);return;}
    if(contact_clock<0)contact_clock=clock_;
    auto at=it->position,frac=it->fraction;
    steering::advance_position(at,frac,it->velocity,contact_clock-clock_);
    Vector towards;
    for(int k=0;k<3;++k)towards[k]=at[k]-p.position[k];
    const auto unit=steering::normalized(t,towards);
    const int speed=steering::length(t,p.velocity);
    for(int k=0;k<3;++k)p.velocity[k]+=(-unit[k]*(speed?speed:100))>>14;
    if(it->last_contact==contact_clock)it->health-=50;
    it->last_contact=contact_clock;
}
}
