#include "vehicle.hpp"
#include "steering.hpp"

#include <cstdlib>

#include <algorithm>
#include <stdexcept>

namespace woj::mission {

PlayerVehicle player_vehicle(int model) {
    switch (model) {
    case 3038: return PlayerVehicle::havoc;
    case 3365: return PlayerVehicle::venom;
    case 782: return PlayerVehicle::rhino;
    case 3483: return PlayerVehicle::raptor;
    case 953: return PlayerVehicle::corsair;
    default: throw std::runtime_error("Unknown PAL campaign player model");
    }
}

int player_max_hull(PlayerVehicle vehicle, int difficulty) {
    // MAING 0x800a51dc..0x800a5284. The Corsair and Rhino use the gyro health branch.
    constexpr std::array<int,3> gyro{10001,7501,5001}, raptor{20001,14001,9001};
    if (difficulty<0 || difficulty>=3) throw std::runtime_error("Invalid PAL difficulty");
    return (vehicle==PlayerVehicle::raptor ? raptor : gyro)[difficulty];
}
int player_weapon_damage(int amount,bool epp,int difficulty) {
    if(difficulty<0 || difficulty>=3)throw std::runtime_error("Invalid PAL difficulty");
    return difficulty==0 && !epp ? amount*2 : amount;
}

void PlayerInventory::configure(int model) {
    *this=PlayerInventory{};
    vehicle=player_vehicle(model);
    if (vehicle==PlayerVehicle::raptor) count=9;
    if (vehicle==PlayerVehicle::rhino) count=6;
    if (vehicle==PlayerVehicle::corsair) count=7;
    primary=vehicle==PlayerVehicle::venom ? 1 : 0;
    slots[primary]=99;
    // GP3DSP 800b9b94..800b9bac starts the plasma counter at 99.
    // EPP is unavailable until a positive rearm grant. An empty but
    // equipped EPP recharges, an unavailable one must stay negative.
    if(vehicle==PlayerVehicle::corsair)slots[5]=-1;
}

// The player overlays test the escort association and the team flag
// before accepting a command. GP3DSP has only the escort slot.
void PlayerInventory::update_support(bool escort,bool ground_team) {
    const bool space=vehicle==PlayerVehicle::corsair;
    const bool walker=vehicle==PlayerVehicle::raptor;
    const int first=space?6:walker?7:vehicle==PlayerVehicle::rhino?4:13;
    slots[first]=escort?1:0;
    if(space)return;
    slots[first+1]=ground_team?1:0;
    if((secondary==first && !escort) || (secondary==first+1 && !ground_team))
        secondary=walker?1:0;
}

// Both overlays write their corrected index back for the next controller
// callback. Do this in simulation so headless and displayed flights agree.
void PlayerInventory::resolve_secondary() {
    if(secondary<0 || custom_gyro)return;
    const bool space=vehicle==PlayerVehicle::corsair;
    const bool gyro=vehicle==PlayerVehicle::havoc || vehicle==PlayerVehicle::venom;
    if(space) {
        // GP3DSP 800c3ef4. An equipped EPP can remain selected at zero.
        if(secondary && (slots[secondary]>0 || (secondary==5 && slots[5]==0)))return;
    } else if(gyro) {
        // GAMEGYRO 800cb044. Neither laser belongs in the secondary list.
        if(secondary>=2 && secondary!=5 && secondary!=6)return;
    } else return;
    for(int i=1;i<int(count);++i) {
        const int next=(secondary+i)%int(count);
        if(space ? next && slots[next]>0 : next>=2 && next!=5 && next!=6 && slots[next]!=0) {
            secondary=next;
            return;
        }
    }
    secondary=-1;
}

void PlayerInventory::next_preview() {
    if(secondary<0)return;
    select_secondary(true);
    resolve_secondary();
}

void PlayerInventory::select_secondary(bool cycle) {
    if(vehicle==PlayerVehicle::corsair && cycle) {
        // GP3DSP 800bb824 accepts *any* nonzero counter including plasma
        // and unavailable EPP. The display resolves these before play resumes.
        for(int i=1;i<=int(count);++i) {
            const int next=(secondary+i)%int(count);
            if(slots[next]) {secondary=next;return;}
        }
        secondary=-1;
        return;
    }
    const int first=vehicle==PlayerVehicle::havoc || vehicle==PlayerVehicle::venom || vehicle==PlayerVehicle::rhino ? 2 : 1;
    if(!cycle && secondary>=first && slots[secondary]!=0 && secondary!=primary)return;
    const int start=cycle && secondary>=first ? secondary-first+1 : 0;
    const int choices=int(count)-first;
    secondary=-1;
    for(int i=0;i<choices;++i) {
        const int slot=first+(start+i)%choices;
        if(slot!=primary && (cycle ? slots[slot]!=0 : slots[slot]>0)) {secondary=slot;return;}
    }
}

void PlayerInventory::select_previous_secondary() {
    const int first=vehicle==PlayerVehicle::havoc || vehicle==PlayerVehicle::venom || vehicle==PlayerVehicle::rhino ? 2 : 1;
    const int choices=int(count)-first;
    if(choices<=0)return;
    const int start=secondary>=first ? secondary-first : 0;
    for(int i=1;i<=choices;++i) {
        const int slot=first+((start-i)%choices+choices)%choices;
        if(slot!=primary && (vehicle==PlayerVehicle::corsair ? slots[slot]>0 : slots[slot]!=0)) {secondary=slot;return;}
    }
    secondary=-1;
}

void PlayerInventory::rearm(const std::vector<int>& row, bool docking) {
    if (row.size()!=15) throw std::runtime_error("Invalid orbital or ground rearm row");
    // MAING stores a separate signed capacity array. Slot zero always has capacity zero.
    slots[0]=99;
    for (unsigned i=0; i<count; ++i) {
        if (docking && i) capacity[i]=row[i];
        if (row[i]<0) slots[i]=-1;
        else if (row[i]>0) slots[i]=std::max(slots[i],row[i]);
    }
    if(vehicle==PlayerVehicle::rhino)primary=slots[1] ? 1 : 0;
    if(vehicle==PlayerVehicle::venom) {
        if(slots[5])primary=5;
        else if(slots[6])primary=6;
    }
    // MAING 8008a36c. Issue one request even when a previous one is pending.
    // Preserve immediate selection in Rhino and authored gyro missions.
    secondary=0;
    cycle_requested=!custom_gyro && vehicle!=PlayerVehicle::corsair && vehicle!=PlayerVehicle::rhino;
    if(vehicle==PlayerVehicle::corsair)resolve_secondary();
    if(vehicle==PlayerVehicle::rhino || custom_gyro)select_secondary(true);
}

} // namespace woj::mission

namespace woj::mission {
namespace {
using Matrix = CorsairMotion::Matrix;
using Vector = CorsairMotion::Vector;

Vector apply_matrix(const Matrix& m, Vector v, bool to_world) {
    Vector out{};
    for(int i=0;i<3;++i)
        for(int j=0;j<3;++j)
            out[i]+=(v[j]*m[to_world ? j*3+i : i*3+j])>>14;
    return out;
}

void rotate_rows(const SteeringTables& tables,Matrix& m,int first,int second,int angle,bool negate_sine) {
    int sine=tables.sine(angle);
    if(negate_sine) sine=-sine;
    const int cosine=tables.cosine(angle);
    for(int j=0;j<3;++j) {
        const int a=m[3*first+j],b=m[3*second+j];
        m[3*first+j]=std::int16_t((a*cosine+b*sine)>>14);
        m[3*second+j]=std::int16_t((b*cosine-a*sine)>>14);
    }
}

Vector body_cross(Vector a,Vector b) {
    return {(a[1]*b[2]-a[2]*b[1])>>14,(a[2]*b[0]-a[0]*b[2])>>14,
            (a[0]*b[1]-a[1]*b[0])>>14};
}

void correct_basis(const SteeringTables& t,Matrix& m) {
    const Vector up{m[3],m[4],m[5]};
    const Vector nose=steering::normalized(t,{m[6],m[7],m[8]});
    if(nose==Vector{}) {
        m={16384,0,0,0,16384,0,0,0,16384};
        return;
    }
    const Vector side=steering::normalized(t,body_cross(up,nose));
    const Vector vertical=body_cross(nose,side);
    for(int i=0;i<3;++i) {m[i]=side[i];m[i+3]=vertical[i];m[i+6]=nose[i];}
}

// Shared signed acceleration law in 800be604, 800bec80 and 800bf2f0.
void command_axis(int& rate,int& ramp,int target,int direction,int maximum,int axis) {
    const bool bank=axis==2;
    const int decay=bank?95:85;
    if(!direction) {
        rate=rate*decay/100;
        ramp=bank ? ramp*decay/100 : 0;
        return;
    }
    if(target==rate) {ramp=0;return;}
    ramp+=direction*2;
    int limit=bank ? direction*80 : target*80/maximum;
    if(direction>0) ramp=std::min(ramp,limit);
    else if(ramp<limit) ramp=axis==0 ? -limit : limit; // GP3DSP yaw's negative branch
    if((target-rate)*direction>0) {
        rate+=direction*std::min(std::abs(ramp),std::abs(target-rate));
    } else rate=rate*decay/100;
}

int accelerate_side(int value,int delta) {
    const int distance=std::abs(7000-value);
    if(std::abs(delta)<distance) return value+delta;
    return value+(delta>0?distance:-distance);
}
}

WeaponBasis launch_basis(const SteeringTables& t,WeaponBasis pose,int yaw,int pitch) {
    rotate_rows(t,pose,0,2,yaw,true);
    rotate_rows(t,pose,1,2,pitch,false);
    return pose;
}

// 80097d84 computes a local roll and pitch to the target. 80095898 applies
// the full roll, clamps only pitch, then re-orthogonalizes the integer matrix.
void steer_projectile(const SteeringTables& t,WeaponBasis& pose,Vector delta,int limit,int spread) {
    const Vector v=steering::normalized(t,delta);
    Vector local{};
    for(int i=0;i<3;++i)
        local[i]=(pose[3*i]*v[0]+pose[3*i+1]*v[1]+pose[3*i+2]*v[2])>>14;
    const int square=16384-local[2]*local[2]/16384;
    const int divisor=square>0?int(t.root(0x40000000/square)):0;
    const int radius=divisor>0?0x400000/divisor:0;
    const int roll=std::int16_t(-t.polar(local[1],local[0]).angle+spread);
    const int pitch=std::int16_t(-t.polar(local[2],radius).angle+spread);
    rotate_rows(t,pose,0,1,roll,false);
    rotate_rows(t,pose,1,2,std::clamp(pitch,-limit,limit),false);
    correct_basis(t,pose);
}

void CorsairMotion::look(const SteeringTables& t,int yaw,int pitch) {
    // Rows are right, up and nose, as update() rotates them.
    if(yaw)rotate_rows(t,basis,0,2,yaw,true);
    if(pitch)rotate_rows(t,basis,1,2,-pitch,false);
}

void CorsairMotion::update(const SteeringTables& t,unsigned pad,int elapsed,const Vector& relative_motion) {
    clock+=elapsed;
    // GP3DSP 800bdc18 and 800be5a4. Damping and thrust operate relative
    // to the moving sector. Collision and movement use world velocity.
    Vector relative=velocity;
    for(int j=0;j<3;++j)relative[j]-=relative_motion[j];
    local=apply_matrix(basis,relative,false);
    for(int j=0;j<3;++j) {
        local[j]=local[j]*(j==2?1020:900)/1024;
        if(std::abs(local[j])<15)local[j]=0;
    }
    const int drive=pad&0x100 ? 1 : pad&0x20 ? -1 : 0;
    if(drive) {
        const int button=drive>0?0x100:0x20;
        const int first=drive>0?1:4;
        if(mode!=first+2) mode=mode==first+1 ? first+2 : clock-drive_release>299 ? first : first+1;
        if(!(previous_pad&button))drive_start=clock;
        if(drive>0) {
            const int target=std::min(100,clock-drive_start)*(mode==1?150:190);
            if(local[2]!=target) forward_accel=std::min(600,std::max(0,forward_accel)+50);
            if(local[2]<target) local[2]+=std::min(forward_accel,target-local[2]);
            else if(local[2]>target)local[2]=local[2]*98/100;
            else forward_accel=0;
        } else if(local[2]) {
            forward_accel=std::max(-600,std::min(0,forward_accel)-50);
            local[2]=local[2]*98/100;
        } else forward_accel=0;
    } else {
        if(previous_pad&0x120) drive_release=clock;
        forward_accel=0;
    }
    if(forward_accel) {
        local[0]=accelerate_side(local[0],rates[0]);
        local[1]=accelerate_side(local[1],rates[2]-rates[1]);
    }
    velocity=apply_matrix(basis,local,true);
    for(int j=0;j<3;++j)velocity[j]+=relative_motion[j];
    const int yaw=(pad&1) ? -1 : (pad&2) ? 1 : 0;
    const int pitch=(pad&0x1000) ? -1 : (pad&0x400) ? 1 : 0;
    const bool assisted=(pad&3)==1 || (pad&3)==2;
    if(assisted)pad|=(pad&1)?4:8;
    const int bank=(pad&4) ? 1 : (pad&8) ? -1 : 0;
    const int directions[3]={yaw,pitch,bank};
    const int buttons[3]={yaw<0?1:2,pitch<0?0x1000:0x400,bank>0?4:8};
    for(int i=0;i<3;++i) {
        if(i==2 && (pad&12)==12) {
            // With both roll commands the positive-roll branch skips target
            // calculation. Its signed caller value is below any angular rate.
            ramp[i]=std::min(80,ramp[i]+2);
            rates[i]=rates[i]*95/100;
            continue;
        }
        if(directions[i] && !(previous_pad&buttons[i]))pressed[i]=clock;
        const int maximum=i==2 ? (assisted?200:400) : 280;
        int target=std::min(100,clock-pressed[i])*directions[i]*maximum/100;
        target-=target*std::abs(local[2])/45000;
        command_axis(rates[i],ramp[i],target,directions[i],maximum,i);
    }
    if(normalizations++>5) {correct_basis(t,basis);normalizations=0;}
    const auto angle=[&](int i){return std::int16_t(elapsed*rates[i])/25;};
    rotate_rows(t,basis,0,1,angle(2),false);
    rotate_rows(t,basis,1,2,angle(1),false);
    rotate_rows(t,basis,0,2,angle(0),true);
    previous_pad=pad;
}
} // namespace woj::mission


#include "vehicle_gyro.hpp"
namespace woj::mission {
void GyroPass::finish(unsigned& seed,int view,bool boost,bool venom,unsigned enabled) {
    // 80110014. Each enabled light consumes a draw, also in the cockpit.
    for(unsigned i=0;i<glow.size();++i) {
        if(!(enabled & (1u<<i))) {glow[i]=0;continue;}
        const int value=steering::next_random(seed);
        glow[i]=boost?128+value%25:64+(value&15);
    }
    exhaust=view!=2 && clock>2000;
    if(exhaust) {
        // The remaster draws continuous plumes. Preserve the original random
        // calls for their offsets and angles, independent of graphics settings.
        for(int i=0;i<5;++i)steering::next_random(seed); // 80110234 or 80110350
        for(int i=0;i<3;++i)steering::next_random(seed); // 80110528
        if(venom) {
            steering::next_random(seed); // 80110654 or 8011074c
            steering::next_random(seed);
        }
    }
    if(renewal) {
        renewal->select(seed);
        renewal=nullptr;
    }
}

void GyroHover::select(unsigned& seed) {
    period=(steering::next_random(seed)&511)+1750;
    strength=(steering::next_random(seed)&31)+5;
}

int GyroHover::update(int velocity,int command,int clock,int pitch,int pad,bool rise,unsigned& seed,
                      GyroPass* pass) {
    // 801119f8. Damping takes precedence over renewal. The new cycle
    // supplies its first impulse on the following call, even at startup.
    if(!command) {
        if(std::abs(velocity)>=150)velocity-=velocity/8;
        else if(clock-start>period) {
            start=clock;
            if(pass)pass->renewal=this;
            else select(seed);
        } else command=clock-start>period/2?-strength:strength;
    }
    if(command || rise) {
        if(command>0 || (pad&64))velocity+=100;
        else if(command<0)velocity-=100;
        velocity=(8192-std::min(8192,std::abs(pitch)))*velocity/8192;
        const int cap=(clock-start>period || (pad&64))?6096:150;
        velocity=std::clamp(velocity,-cap,cap);
    }
    return velocity;
}

void VenomVelocity::update(const SteeringTables& t,const VenomActuators& a,const steering::Matrix& basis,
                          int pitch,int& bank,int pad,int previous_pad,int clock,unsigned& seed,GyroPass* pass) {
    const bool rise=(pad&64) || (pad&12)==12;
    auto approach=[](int value,int target,int step) {
        return value+std::clamp(target-value,-step,step);
    };
    auto damp=[](int n,int div) {n-=n/div;return std::abs(n)<div?0:n;};
    auto strafe=[&](steering::Vector& local) {
        side_bank=std::int16_t(3078*a.strafe/400);
        const int speed=std::abs(5000*side_bank/3078);
        const int angle=std::int16_t(bank+side_bank);
        const int cosine=t.cosine(std::abs(angle)),sine=t.sine(std::abs(angle));
        const int sideways=(angle<0?1:-1)*speed*cosine/16384;
        const int vertical=speed*sine/16384;
        local[0]=approach(local[0],sideways,std::abs(a.strafe));
        local[1]=approach(local[1],vertical,std::abs(a.strafe));
    };
    if(a.grade==1 || a.grade==2) {
        auto local=apply_matrix(basis,velocity,false);
        local[0]=damp(local[0],8);
        local[1]=damp(local[1],16);
        strafe(local);
        if(rise) {
            const int speed=6000*a.lift/325;
            local[2]=approach(local[2],(pitch<0?1:-1)*speed*t.sine(std::abs(pitch))/16384,std::abs(a.lift));
            local[1]=approach(local[1],speed*t.cosine(std::abs(pitch))/16384,std::abs(a.lift));
        }
        local[2]=a.surge_velocity(local[2],pitch);
        local_surge=local[2];
        velocity=apply_matrix(basis,local,true);
        if(rise) {
            if(pad&256) {
                velocity[1]=std::max(0,velocity[1]);
            } else if((previous_pad&256) || lifting) {
                lifting=1;
                if(velocity[1]<0)velocity[1]=0;
                else lifting=0;
            } else {
                velocity[1]=std::max(0,velocity[1]);
                lifting=0;
            }
        } else lifting=0;
        saved_vertical=velocity[1];
        bank_limit=8192+std::abs(a.throttle)*3731/230;
    } else if(a.grade==3) {
        const int drag=std::min(16000,std::abs(pitch)*5);
        velocity[0]-=drag*velocity[0]/256000;
        velocity[2]-=drag*velocity[2]/256000;
        auto local=apply_matrix(basis,velocity,false);
        local[0]=damp(local[0],32);
        local[2]=damp(local[2],32);
        strafe(local);
        local_surge=local[2];
        velocity=apply_matrix(basis,local,true);
        velocity[1]=hover.update(velocity[1],a.throttle,clock,pitch,pad,rise,seed,pass);
        bank_limit=8192;
    }
    bank=std::clamp(bank,-bank_limit,bank_limit);
}
} // namespace woj::mission

namespace woj::mission {
void VenomAttitude::controls(int pad,int previous,int clock,int elapsed) {
    pitch_rate-=pitch_rate/16;
    for(int direction:{1,-1}) {
        const int bit=direction>0?0x400:0x1000;
        if(!(pad&bit) || (pad&0x200))continue;
        if(!(previous&bit)) {pitch_start=clock;pitch_rate=0;}
        const int age=clock-pitch_start;
        const int demand=direction*(age<600?((-504*age/600+1008)*age/600+96):600);
        const int resistance=(pitch*direction>0)?-direction*((600*pitch/16000)*pitch/16000):0;
        pitch_rate+=(demand-pitch_rate)/6;
        const int rate=direction>0?std::max(0,resistance+pitch_rate):std::min(0,resistance+pitch_rate);
        pitch_delta=std::int16_t(rate*elapsed)/25;
        pitch=std::clamp(int(std::int16_t(pitch+pitch_delta)),-16000,16000);
    }
    auto turn_demand=[&]() {
        const int age=clock-bank_start;
        return age<1100?(-204*age/1100+408)*age/1100+116:320;
    };
    auto drag=[&]() {return (bank*320/8192)*bank/8192;};
    if(pad&1) {
        if(!(previous&1))bank_start=clock;
        bank=std::min(8192,int(std::int16_t(bank+std::max(0,turn_demand()-drag()))));
    } else if(bank>0) {
        int change=-drag()-10;
        if(pad&1)change*=2;
        change-=80;
        change+=(bank>>13)*56;
        bank=std::max(0,int(std::int16_t(bank+change)));
    }
    if(pad&2) {
        if(!(previous&2))bank_start=clock;
        bank=std::max(-8192,int(std::int16_t(bank-turn_demand()+drag())));
    } else if(bank<0) {
        int change=drag()+10;
        if(pad&1)change*=2;
        change+=80;
        change-=(bank/8192)*56;
        bank=std::min(0,int(std::int16_t(bank+change)));
    }
}
steering::Matrix VenomAttitude::orient(const SteeringTables& t,const VenomActuators& a,int side_bank,int bank_limit,int elapsed) {
    pitch=std::clamp(pitch,-16000,16000);
    const int target=std::int16_t(a.grade==3?-16384-pitch:a.grade==1?(a.throttle-100)*126-16384:(a.throttle+230)*81-27000);
    rotor=std::clamp(rotor+(target-rotor)/16,-27000,0);
    yaw_step=38*bank*elapsed/std::max(1,bank_limit);
    yaw=std::int16_t(yaw-yaw_step);
    return steering::euler(t,std::int16_t(bank+side_bank),pitch,yaw);
}
} // namespace woj::mission
