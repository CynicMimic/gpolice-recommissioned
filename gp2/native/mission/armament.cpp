#include "armament.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace woj::mission {
namespace {
int word(std::istream& in) {
    unsigned value=0;
    for(int i=0;i<4;++i) {
        const int byte=in.get();
        if(byte==EOF)throw std::runtime_error("Truncated original player weapon data");
        value|=unsigned(byte)<<(8*i);
    }
    return std::int32_t(value);
}
void spend(int& count,int amount=1) {
    if(count>=0)count=std::max(0,count-amount);
}
}

WeaponAssets WeaponAssets::load(const std::filesystem::path& path) {
    WeaponAssets assets;
    std::ifstream file(path,std::ios::binary);
    if(!file)return assets;
    char magic[8];
    if(!file.read(magic,8))throw std::runtime_error("Truncated original player weapon data");
    const bool original_cache=std::string(magic,8)==std::string("WOJGUN1\0",8);
    if(!original_cache && std::string(magic,8)!=std::string("WOJGUN2\0",8))
        throw std::runtime_error("Invalid original player weapon data");
    for(auto& mount:assets.muzzles)for(int& value:mount)value=word(file);
    const int rows=word(file);
    if(rows<1 || rows>32)throw std::runtime_error("Invalid missile profile count");
    for(int i=0;i<rows;++i) {
        const int id=word(file);
        auto& p=assets.missiles[id];
        p.flags=word(file);p.turn_rate=word(file);p.turn_limit=word(file);
        p.urban_life=word(file);p.space_life=word(file);p.launch_speed=word(file);
        if(original_cache) {
            constexpr std::array<int,20> pal_period{0,200,0,100,0,1100,200,200,0,500,350,100,1100,100,350,1100,200,1100,100,100};
            p.period=pal_period.at(id);
        } else p.period=word(file);
        p.ignition=word(file);p.damage=word(file);p.cruise=word(file);
    }
    return assets;
}

Muzzle Armament::next_rail() {
    rail^=1;
    return rail ? Muzzle::right : Muzzle::left;
}

void Armament::shot(WeaponEffect effect,Muzzle muzzle,int type,int index,int pitch,int yaw) {
    requests.push_back({effect,muzzle,type,index,pitch,yaw});
}

void Armament::fire_primary(PlayerInventory& inv) {
    if(primary_lockout)return;
    const auto vehicle=inv.vehicle;
    const int slot=inv.primary;
    int& ammo=inv.slots[slot];
    const bool laser=vehicle==PlayerVehicle::venom && (slot==5 || slot==6);
    if(laser || (vehicle==PlayerVehicle::rhino && slot==1)) {
        const int delay=vehicle==PlayerVehicle::rhino?200:100;
        if(ammo>4 && clock-laser_last>delay) {
            shot(WeaponEffect::laser,vehicle==PlayerVehicle::rhino?Muzzle::payload:next_rail(),slot==6?16:10);
            spend(ammo,5);laser_last=clock;
        }
    } else if(vehicle==PlayerVehicle::raptor) {
        recoil=std::min(1024,recoil+64);
        if(ammo<31 && clock-primary_last<1280)--ammo;
        else if(clock-primary_last>160) {
            shot(WeaponEffect::bullet,Muzzle::cannon,ammo<31?18:17);
            ammo=std::max(0,ammo-1);primary_last=clock;
        }
    } else if(vehicle==PlayerVehicle::corsair) {
        if(ammo>0 && clock-primary_last>100) {
            rail^=1;
            shot(WeaponEffect::bullet,rail?Muzzle::extra:Muzzle::cannon,11);
            spend(ammo,3);primary_last=clock;
        }
    } else if(vehicle==PlayerVehicle::venom) {
        recoil+=64;
        if(recoil>1024)recoil=1024;
        else if(ammo!=0 && clock-primary_last>37) {
            scatter_alternate=!scatter_alternate;
            shot(WeaponEffect::bullet,Muzzle::cannon,scatter_alternate?19:20);
            spend(ammo);primary_last=clock;
        }
    } else if(ammo>=(vehicle==PlayerVehicle::rhino?5:1) && clock-primary_last>150) {
        shot(WeaponEffect::bullet,Muzzle::cannon,7);
        spend(ammo);primary_last=clock;
    }
    for(auto& req:requests)req.primary=true;
}

void Armament::fire_secondary(PlayerInventory& inv,int slot,int target) {
    if(slot<0 || inv.slots[slot]==0)return;
    const auto vehicle=inv.vehicle;
    const bool space=vehicle==PlayerVehicle::corsair;
    const bool walker=vehicle==PlayerVehicle::raptor;
    const bool road=vehicle==PlayerVehicle::rhino;
    int& ammo=inv.slots[slot];
    const int wingman=space?6:walker?7:road?4:13;
    if(slot>=wingman) {
        if(clock-command_last>1500) {
            shot(slot==wingman?WeaponEffect::wingman:WeaponEffect::ground_team,Muzzle::cannon,0);
            requests.back().target=target;
            command_last=clock;
        }
        return;
    }
    auto rocket=[&](int interval,int type,Muzzle port,int pitch=0) {
        if(clock-secondary_last<=interval)return;
        shot(WeaponEffect::missile,port,type,1,pitch);
        requests.back().target=target;
        spend(ammo);secondary_last=clock;
    };
    auto begin_burst=[&](int interval,int n) {
        if(burst || clock-secondary_last<=interval)return;
        burst=n;burst_slot=slot;spend(ammo);
        if(walker)primary_lockout=20;
    };
    if(space) {
        switch(slot) {
        case 1:
            if(clock-secondary_last>4000) {
                shot(WeaponEffect::missile,Muzzle::left,13,1,0,800);
                shot(WeaponEffect::missile,Muzzle::right,13,2,0,-800);
                shot(WeaponEffect::missile,Muzzle::cannon,13,3,-800);
                for(auto& request:requests)if(!request.primary)request.target=target;
                spend(ammo);secondary_last=clock;
            }
            break;
        case 2:if(lock_count==8)begin_burst(4000,8);break;
        case 3:
            if(clock-secondary_last>400) {
                shot(WeaponEffect::bomb,Muzzle::extra,10);spend(ammo);secondary_last=clock;
            }
            break;
        case 4:
            if(!burst && clock-secondary_last>500) {
                rail^=1;
                begin_burst(500,3);
            }
            break;
        case 5:
            if(clock-secondary_last>1000 && ammo>0) {
                shot(WeaponEffect::epp,Muzzle::left,0);spend(ammo);secondary_last=clock;
            }
            break;
        }
    } else if(walker) {
        switch(slot) {
        case 1:begin_burst(200,1);break;
        case 2:begin_burst(1000,3);break;
        case 3:
            if(clock-bomb_last>1500) {
                shot(WeaponEffect::missile,Muzzle::payload,17);spend(ammo);
                primary_lockout=20;bomb_last=clock;
            }
            break;
        case 4:begin_burst(2000,6);break;
        case 6:
            if(ammo>4 && clock-epp_last>500) {
                shot(WeaponEffect::epp,Muzzle::left,0);spend(ammo,5);epp_last=clock;primary_lockout=20;
            }
            break;
        }
    } else if(road) {
        if(slot==2)rocket(1300,18,Muzzle::payload,-8192);
    } else {
        switch(slot) {
        case 2:case 8:case 10:
            if(clock-secondary_last>(slot==10?750:900))rocket(slot==10?750:900,slot==2?11:slot==8?1:10,next_rail());
            break;
        case 3:
            if(clock-bomb_last>1000) {
                shot(WeaponEffect::bomb,Muzzle::payload,11);spend(ammo);bomb_last=clock;
            }
            break;
        case 4:case 11:
            if(clock-epp_last>(slot==11?4000:500) && (slot==11 || ammo>4)) {
                shot(WeaponEffect::epp,Muzzle::payload,slot==11?1:0);
                spend(ammo,slot==11?1:5);epp_last=clock;
            }
            break;
        case 5:case 6:
            if(ammo>4 && clock-laser_last>100) {
                shot(WeaponEffect::laser,next_rail(),slot==6?16:10);
                spend(ammo,5);laser_last=clock;
            }
            break;
        case 7:
            if(clock-secondary_last>900) {
                shot(WeaponEffect::missile,Muzzle::left,1,1,1000,3000);
                shot(WeaponEffect::missile,Muzzle::right,1,1,-1000,-3000);
                spend(ammo);secondary_last=clock;
                for(auto& req:requests)if(!req.primary)req.target=target;
            }
            break;
        case 9:begin_burst(1000,8);break;
        case 12:
            if(!cluster && clock-cluster_last>600){cluster=5;spend(ammo);}
            break;
        }
    }
}

void Armament::salvo(PlayerInventory& inv,int target) {
    const bool walker=inv.vehicle==PlayerVehicle::raptor,space=inv.vehicle==PlayerVehicle::corsair;
    if(cluster && clock-cluster_last>500) {
        shot(WeaponEffect::bomb,Muzzle::payload,12);--cluster;cluster_last=clock;
    }
    if(!burst)return;
    int gap=75;
    if(walker && (burst_slot==1 || burst_slot==2))gap=100;
    if(clock-secondary_last<=gap)return;
    if(walker && burst_slot==1) {
        const Muzzle racks[]={Muzzle::left,Muzzle::cannon,Muzzle::payload,Muzzle::cannon};
        shot(WeaponEffect::missile,racks[rail%4],14);
        rail=(rail+1)%4;
    } else if((walker && burst_slot==2) || (space && burst_slot==4)) {
        shot(WeaponEffect::missile,next_rail(),burst==1?12:15);
    } else {
        const int type=walker?6:space?19:9;
        const int n=burst;
        const bool right=n<=(walker?3:4);
        shot(WeaponEffect::missile,right?Muzzle::right:Muzzle::left,type,walker?n:1);
        auto& req=requests.back();
        req.burst_member=n;
        constexpr int walker_side[]={0,175,300,175,-175,-300,-175};
        constexpr int walker_up[]={0,275,0,-275,275,0,-275};
        constexpr int other_side[]={0,175,300,300,175,-175,-300,-300,-175};
        constexpr int other_up[]={0,-275,-100,100,275,275,100,-100,-275};
        req.side_impulse=walker?walker_side[n]:other_side[n];
        req.up_impulse=walker?walker_up[n]:other_up[n];
        req.target=space && lock_count>=n?locked[n-1]:walker?target:-1;
    }
    --burst;secondary_last=clock;
    if(!burst && space && burst_slot==2) {lock_count=0;locked.fill(-1);burst_completed=clock;}
}

void Armament::rearm(PlayerInventory& inv,const std::vector<int>& row,bool docking,bool opening) {
    inv.rearm(row,docking);
    // Only opening loads precede the gameplay clock reset.
    if(opening && inv.cycle_requested)cycle_last=clock;
}

void Armament::update(PlayerInventory& inv,int elapsed,bool primary,bool secondary,bool cycle,int target,int classification,
                      bool previous) {
    clock+=elapsed;requests.clear();
    const auto vehicle=inv.vehicle;
    const bool space=vehicle==PlayerVehicle::corsair,walker=vehicle==PlayerVehicle::raptor;
    const int slot=inv.primary,epp=space?5:walker?6:vehicle==PlayerVehicle::rhino?-1:4;
    int& charge=inv.slots[slot];
    if(!primary && clock>primary_refill) {
        const int step=slot==0 && vehicle!=PlayerVehicle::rhino?1:5;
        if(charge>0 || space || walker || vehicle==PlayerVehicle::havoc || (slot==1 && vehicle==PlayerVehicle::venom))
            charge=std::min(space?100:99,charge+step);
        primary_refill=clock+(space?100:walker?30:150);
    }
    if(epp>=0 && !secondary && clock>epp_refill && (space?inv.slots[epp]>=0:inv.slots[epp]>0)) {
        inv.slots[epp]=std::min(space?10:99,inv.slots[epp]+(space?1:5));
        epp_refill=clock+(vehicle==PlayerVehicle::venom?150:300);
    }
    // GAMEGYRO 80112f74 reacquires a loaded secondary before cycling or
    // firing. Even an unlisted laser can fire on the next controller call.
    const bool gyro=!inv.custom_gyro && (vehicle==PlayerVehicle::havoc || vehicle==PlayerVehicle::venom);
    if(gyro && inv.secondary<0)inv.select_secondary();
    if(space && !inv.secondary)inv.secondary=1;
    const bool ready=clock-cycle_last>=300;
    const bool forward=inv.cycle_requested || (cycle && !held_cycle) ||
                       (!space && inv.secondary>0 && inv.secondary_amount()==0);
    if(!secondary && previous && !held_previous) {
        inv.cycle_requested=false;
        // A previous-weapon press replaces any queued forward steps.
        if(queued_direction>0)queued_cycles=0;
        queued_direction=-1;
        queued_cycles=std::min(3,queued_cycles+1);
    } else if(!secondary && forward) {
        if(queued_direction<0) {queued_cycles=0;queued_direction=1;}
        // A ready callback consumes a queued step even on a new press.
        if(!ready || !queued_cycles)queued_cycles=std::min(3,queued_cycles+1);
        // GAMEGYRO 80114e18 clears on the first attempt. GAMERAPT
        // 80122568 keeps requesting until a step can actually run.
        if(!walker || ready)inv.cycle_requested=false;
    }
    if(!secondary && queued_cycles && ready) {
        previous_secondary=inv.secondary>0 ? inv.secondary : -1;
        if(queued_direction<0)inv.select_previous_secondary();
        else inv.select_secondary(true);
        --queued_cycles;cycle_last=clock;
        if(!queued_cycles)queued_direction=1;
    }
    if(!space && !gyro && inv.secondary<0)inv.select_secondary();
    if(primary)fire_primary(inv);
    if((!primary || (!secondary && vehicle==PlayerVehicle::venom)) && recoil) {
        recoil-=recoil/32;if(recoil>32)recoil=0;
    }
    if(primary_lockout>0)--primary_lockout;
    if(space && target>=0 && clock-lock_last>300) {
        if(inv.secondary==2 && held_secondary && lock_count<8 && clock-secondary_last>4000 &&
           clock-burst_completed>75 && classification!=0) {
            locked[lock_count]=target;locked_at[lock_count++]=clock;
        }
        lock_last=clock;
    }
    if(secondary)fire_secondary(inv,inv.secondary,target);
    if(space && !secondary && held_secondary && inv.secondary==2 && lock_count && !burst &&
       clock-secondary_last>4000 && inv.slots[2]!=0) {
        burst=lock_count;burst_slot=2;spend(inv.slots[2]);
    }
    salvo(inv,target);
    held_secondary=secondary;held_cycle=cycle;held_previous=previous;
}

}
