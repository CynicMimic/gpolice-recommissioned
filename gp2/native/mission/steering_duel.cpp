#include "steering_duel.hpp"
#include "infantry.hpp"

#include <algorithm>
#include <cstdlib>

namespace woj::mission::steering {
namespace {
bool flying(int role) {return role==14 || role==15 || role==1003 || role==1006;}
int weighted_range(const Vector& delta,int divisor) {
    return std::abs(delta[0])+std::abs(delta[1])/divisor+std::abs(delta[2]);
}
Vector relative(Vector a,const Vector& b) {
    for (int i=0;i<3;++i) a[i]-=b[i];
    return a;
}
bool closing(const SteeringTables& t,const Vector& difference,const Vector& speed) {
    const auto a=normalized(t,difference), b=normalized(t,speed);
    int sum=0;
    for (int i=0;i<3;++i) sum+=a[i]*b[i];
    return static_cast<std::int16_t>(sum>>14)<0;
}
int speed_limit(int relative_speed,int factor) {
    // Both PAL operands pass through the 32-bit LO register before division.
    const auto product=static_cast<std::int32_t>(unsigned(relative_speed)*unsigned(factor));
    return product/30000;
}
Vector breakaway(const SteeringTables& t,const DuelPilot& self,bool ground,unsigned& seed) {
    auto draw=[&]() {return next_random(seed);};
    auto byte=[&]() {return std::uint8_t(draw());};
    int yaw;
    if (ground) yaw=(draw()&8191)-4096;
    else {
        const bool reverse=byte()<101;
        const bool right=byte()<129;
        const int amount=reverse ? 20000+draw()%4096 : 4096+draw()%2048;
        yaw=right?amount:-amount;
    }
    int pitch;
    if (byte()<101) pitch=ground?draw()%3000-2000:7000-draw()%2000;
    else pitch=draw()%2000-7000;
    const int cy=t.cosine(yaw),sy=t.sine(yaw),cp=t.cosine(pitch),sp=t.sine(pitch);
    Vector point;
    for (int i=0;i<3;++i) {
        int z=(self.orientation[i]*sy+self.orientation[6+i]*cy)>>14;
        int direction=(-self.orientation[3+i]*sp+z*cp)>>14;
        point[i]=self.position[i]+int(std::int64_t(direction)*140000>>14);
    }
    return point;
}
}
bool guided_lock(const SteeringTables& t,const Guns& guns,const DuelPilot& self,Vector target,int now) {
    if(!guided_type(guns.profile) || !guns.missiles || guns.skill!=3 || now<guns.secondary_ready_at)return false;
    const auto delta=relative(target,self.position);
    const int range=weighted_range(delta,16);
    if(range<=40000 || range>=150000)return false;
    const auto direction=normalized(t,delta);
    int dot=0;
    for(int i=0;i<3;++i)dot+=direction[i]*self.orientation[6+i];
    return std::int16_t(dot>>14)>=0x376e;
}

DuelDecision duel(const SteeringTables& t,DuelPilot& self,DuelPilot& target,bool mutual,
                  int clock,int lead,unsigned& seed) {
    DuelDecision action;
    const bool aircraft=flying(target.role);
    const auto delta=relative(target.position,self.position);
    const auto speed=relative(target.velocity,self.velocity);
    auto draw=[&]() {return next_random(seed);};
    switch (self.state) {
    case 0:
        if (mutual && target.command==6 && target.role==15) {
            if (target.state==9) {
                self.state=11;
                self.deadline=clock+10000+draw()%10000;
            } else {
                self.state=9;
                target.state=11;
                target.deadline=clock+10000+draw()%10000;
            }
        } else {
            self.state=9;
            self.deadline=-1;
        }
        self.prior_hull=self.hull;
        break;
    case 9: {
        const int range=weighted_range(delta,16);
        int limit=32000;
        if (aircraft) {
            const int adjustment=self.period*(self.skill==1?100:self.skill==2?250:self.skill==3?400:0);
            if (closing(t,delta,speed)) {
                limit=12000+speed_limit(weighted_range(speed,16),108000);
                if (range<2*limit && target.role!=14)
                    self.cruise=int(std::max(unsigned(self.maximum)>>1,unsigned(self.cruise-adjustment)));
            } else {
                limit=12000;
                self.cruise=int(std::min(unsigned(self.maximum),unsigned(self.cruise+adjustment)));
            }
        }
        if (range<limit || self.prior_hull-self.hull>500) {
            self.state=10;
            self.prior_hull=self.hull;
            self.cruise=self.maximum;
            self.destination=breakaway(t,self,!aircraft,seed);
            action.route=DuelDecision::Route::terrain_clamped;
            action.point=self.destination;
            if (self.skill==1) self.deadline=clock+9000+draw()%16000;
            if (self.skill==2) self.deadline=clock+6000+draw()%14000;
            if (self.skill==3) self.deadline=clock+4000+draw()%10000;
            break;
        }
        int duration=self.period*lead;
        if (self.skill==1) duration=0;
        else if (self.skill==2) duration/=2;
        action.route=DuelDecision::Route::target;
        action.requests_gun=true;
        for (int i=0;i<3;++i) action.point[i]=target.position[i]+duration*target.velocity[i]/256;
        break;
    }
    case 10: {
        int limit=120000;
        if (aircraft) {
            limit=90000+(closing(t,delta,speed)?speed_limit(weighted_range(speed,16),110000):
                          (3-self.skill)*10000);
        }
        if (clock>self.deadline || weighted_range(delta,4)>limit) {
            self.state=9;
            self.prior_hull=self.hull;
        } else {
            action.route=DuelDecision::Route::target;
            action.point=self.destination;
        }
        break;
    }
    case 11:
        self.cruise=self.maximum;
        if (clock<=self.deadline) {
            // 800214a0 multiplies the difference by 16. No translation follows.
            for (int i=0;i<3;++i) self.destination[i]=-16*delta[i];
            action.route=DuelDecision::Route::terrain_clamped;
            action.point=self.destination;
        } else {
            self.state=9;
            self.prior_hull=self.hull;
            if (target.command==6 && target.role==15) {
                target.state=11;
                target.prior_hull=self.hull;
            }
            const int difference=self.skill-target.skill;
            const int duration=10000+3000*std::clamp(difference,-2,2);
            target.deadline=clock+duration+draw()%duration;
        }
        break;
    }
    return action;
}
EscortDecision escort(const SteeringTables& t,int& state,Vector& offset,int& slot,unsigned& seed,
                      Vector position,int maximum,const EscortTarget& target) {
    EscortDecision action;
    if (target.placement_class==6 || (!target.waypoint && !target.active)) return action;
    if (state==0) {
        // Angular positions in the two six-slot PAL MAING tables at 800b2d8c.
        constexpr int transport_yaw[]{1000,-31768,11922,-20844,22844,-9922};
        constexpr int other_yaw[]{1000,-31768,-20844,11922,22844,-9922};
        int index=slot%6;
        slot=(slot+1)%12;
        int range=10000,pitch=2048,yaw=other_yaw[index];
        if (!target.waypoint && target.role==14) {
            yaw=transport_yaw[index];
            range=target.radius*2;
            pitch=(next_random(seed)&8191)-4096;
        } else if (!target.waypoint) {
            if (target.team_formation) range=target.radius*3;
            else if (target.role!=35) {
                // 800781bc uses the orbital drawable radius without the city
                // clearance; only orbital class zero gets the extra 50000.
                range=target.radius*3+(target.space?0:20000);
                if(target.space && target.placement_class==0)range+=50000;
            }
            if (target.placement_class==0 || (!target.team_formation &&
                (target.placement_class==13 || target.placement_class==14)))
                range+=5000;
            const bool lower=((slot%2 + (slot<6))%2)==0;
            if (lower && target.role!=16 && target.role!=17) pitch=-2048;
        }
        int flat=t.cosine(pitch), y=-t.sine(pitch);
        const Vector nose{(flat*t.sine(yaw))>>14,y,(flat*t.cosine(yaw))>>14};
        for (int i=0;i<3;++i) offset[i]=int(std::int64_t(range)*nose[i]>>14);
        state=18;
    } else if (state==18) {
        action.move=true;
        action.point=target.position;
        action.speed=maximum;
        if (!target.waypoint) {
            for(int i=0;i<3;++i) action.point[i]+=offset[i];
            const int distance=weighted_range(relative(action.point,position),4);
            const bool loose=target.role==14 || (!target.team_formation &&
                (target.role==1003 || target.role==1005 || target.role==1006));
            const int threshold=loose?140000:32768;
            if (distance<threshold) {
                action.speed=int(unsigned(maximum-6)*unsigned(distance)/unsigned(threshold))+6;
                if (target.placement_class==0 && action.speed<3000) action.speed=-action.speed;
            }
        }
    }
    return action;
}

GunRound muzzle_round(const SteeringTables& t,const SteeringTables::Mount& mount,const GunRequest& shot,
                      Vector position,Vector fraction,const Matrix& frame,Vector target,unsigned& seed) {
    GunRound round;
    Vector nose;
    for (int i=0;i<3;++i) {
        int offset=fraction[i], facing=0;
        for (int j=0;j<3;++j) {
            offset+=int((std::int64_t(mount.position[j])*256*frame[j*3+i])>>14);
            facing+=mount.orientation[6+j]*frame[j*3+i];
        }
        round.origin[i]=position[i]+(offset>>8);
        nose[i]=std::int16_t(facing>>14);
    }
    if (shot.aimed) nose=normalized(t,relative(target,round.origin));
    if ((shot.descriptor&3)==1 && shot.skill==4) {
        round.direction=normalized(t,nose);
        round.direction[1]+=shot.vertical_error;
        round.direction[0]+=std::int16_t(shot.descriptor>>16)/2;
    } else {
        if ((shot.descriptor&3)!=1 && shot.skill>=1 && shot.skill<=3) {
            constexpr int spread[]{0,150,70,35};
            for (auto& d:nose) d+=next_random(seed)%spread[shot.skill]-2*spread[shot.skill];
        }
        round.direction=normalized(t,nose);
    }
    return round;
}
unsigned road_fire(const SteeringTables& t,Guns& guns,Vector position,const Matrix& frame,Vector target,
                   int now,unsigned spent,unsigned& seed,const std::function<bool()>& clear,const GunEmitter& emit,
                   Infantry* infantry,int* heading,int* speed) {
    // GP3DGR 800c4314, the ordinary road-vehicle armament path.
    if(infantry && infantry->recovery>10) {
        infantry->recovery=std::uint8_t(infantry->recovery+1);
        if(infantry->recovery<=int(next_random(seed)%90+40))return 0;
        infantry->recovery=1;return 1;
    }
    if (!guns.mounts[0] || spent==((guns.profile>>18)&1023) || now<guns.ready_at) return 0;
    const auto delta=relative(target,position);
    if (weighted_range(delta,4)>=100000) return 0;
    struct Recovery {
        Infantry* infantry;
        ~Recovery(){if(infantry)infantry->recovery=std::uint8_t(infantry->recovery+1);}
    } recovery{infantry};
    if(!clear())return 0;
    const auto aim=normalized(t,delta);
    const int elevation=(aim[0]*frame[3]+aim[1]*frame[4]+aim[2]*frame[5])>>14;
    if (elevation<=-8192) return 0;
    if(infantry) {
        const int desired=t.polar(delta[2],delta[0]).angle;
        const int difference=std::int16_t(*heading-desired);
        *heading=std::abs(difference)<2048?std::int16_t(desired):std::int16_t(*heading+(difference<0?2048:-2048));
    }
    int interval=guns.skill==3?400:guns.skill==2?700:1100;
    if(infantry)interval=120;
    if ((guns.mounts[0]&252)==56 || (guns.mounts[0]&252)==60) interval*=7;
    unsigned result=0;
    // 800c4314 visits only the first two bound transforms, even when the
    // profile contains a third descriptor (the ScoutBike is one such case).
    for (unsigned i=0;i<2 && guns.mounts[i];++i) {
        if (!(spent&(1u<<i)) && (next_random(seed)&1023)>800 &&
            emit({int(i),guns.skill,0,guns.mounts[i],true})) {
            result|=1u<<i;
            guns.ready_at=now+interval;
            if(infantry) {*speed=0;infantry->phase=5;infantry->recovery=std::uint8_t(infantry->recovery+1);}
        }
    }
    return result;
}
unsigned fire_guns(const SteeringTables& tables,Guns& guns,Vector position,const Matrix& frame,
                   Vector target,int now,unsigned spent,const std::function<unsigned&()>& start_check,
                   const std::function<bool()>& clear,const GunEmitter& emit) {
    if (!(guns.mounts[0]&3) || spent==((guns.profile>>18)&1023) || now<guns.ready_at) return 0;
    auto delta=relative(target,position);
    int range=weighted_range(delta,4);
    const bool transport=(guns.profile&12)==4;
    if (transport) range/=2;
    if (range>=130000 || !clear()) return 0;
    const auto direction=normalized(tables,delta);
    Vector local{};
    for (int row=0;row<3;++row) {
        int dot=0;
        for(int i=0;i<3;++i) dot+=direction[i]*frame[3*row+i];
        local[row]=std::int16_t(dot>>14);
    }
    const unsigned sector=(local[2]>0?1:2)|(local[1]>0?16:32)|(local[0]>0?8:4);
    if (sector&1) guns.forward_contact=true;
    if (!(sector & (guns.profile>>12) & 63)) return 0;
    const int forward_interval=guns.skill==3?200:guns.skill==2?(transport?350:275):(transport?550:350);
    const int aimed_interval=guns.skill==3?300:guns.skill==2?(transport?550:425):550;
    // 8007e278 is reached only after the cooldown, range, sight and
    // sector checks. One roll starts the entire pass across the mounts.
    auto& seed=start_check();
    const int error=next_random(seed)%300-150;
    unsigned fired=0;
    bool rotate=false;
    for (int slot=0;slot<10;++slot) {
        const unsigned mount=guns.mounts[slot];
        if (!(mount&3)) break;
        if ((spent&(1u<<slot)) || !(sector & (mount>>8) & 63)) continue;
        bool fixed=(mount&0x103)==0x101, aimed=true;
        const int threshold=(mount&252)==4 ? 0x376d : 0x15e3;
        bool in_arc=false;
        switch ((mount>>8)&63) {
        case 1: in_arc=local[2]>=threshold;break;
        case 2: in_arc=local[2]<=-threshold;break;
        case 4: in_arc=local[0]<=-threshold;break;
        case 8: in_arc=local[0]>=threshold;break;
        case 16: in_arc=local[1]>=threshold;break;
        case 32: in_arc=local[1]<=-threshold;break;
        }
        if (fixed && local[2]<0x3ff2) {
            if (slot!=guns.next_mount || !in_arc) continue;
            aimed=false;
        } else if (!fixed) {
            if ((next_random(seed)&1023)<=800 || !in_arc) continue;
        }
        if (emit({slot,fixed && aimed?4:guns.skill,error,mount,aimed})) {
            fired|=1u<<slot;
            guns.ready_at=now+(fixed && aimed?aimed_interval:forward_interval);
            if (!aimed) rotate=true;
        }
    }
    if (rotate) {
        ++guns.next_mount;
        if (guns.role!=14 && (guns.next_mount>=10 || !(guns.mounts[guns.next_mount]&256)))
            guns.next_mount=0;
    }
    return fired;
}

}
