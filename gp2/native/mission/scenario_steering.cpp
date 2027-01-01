#include "npc_projectile.hpp"
#include "projectile_visual.hpp"
#include "scenario.hpp"
#include "scene_timing.hpp"
#include "transport_attack.hpp"
#include "transport_roll.hpp"
#include "steering_traffic.hpp"
#include "flight_geometry.hpp"
#include "team_defense.hpp"
#include "ground_return.hpp"
#include "ground_avoidance.hpp"
#include "raptor_avoidance.hpp"
#include "dome_route.hpp"
#include "city_course.hpp"
#include "raptor_guns.hpp"
#include "target_group.hpp"
#include "target_scan.hpp"
#include "aircraft_contact.hpp"
#include "aircraft_death.hpp"
#include "landing_pad.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace woj::mission {
namespace {
constexpr double tau=6.2831853071795864769;
constexpr double velocityScale=1040.0/256;
// MAING 800b4b2c. The Rhino carries a rotating row-16 gun.
constexpr GroundTurretSpec rhino_gun{16};
steering::Vector to_integer(Vec3 p) { return {int(p.x),int(p.y),int(p.z)}; }
// A PAL transform keeps the low eight bits separately. Read its signed
// high word for a turn or a hit, including positions just below zero.
steering::Vector projectile_position(Vec3 p) {
    return {int(std::floor(p.x)),int(std::floor(p.y)),int(std::floor(p.z))};
}
int mission_region(const FlightWorld& world,steering::Vector p) {
    if(world.space && world.retail)return world.retail->orbital_region(p);
    return world.urban_region(p);
}
// An aircraft in a tunnel can be outside the inset playable area.
// Keep ownership up to the full dome boundary.
int dome_at(const FlightWorld& world,const steering::Vector& p,int fallback) {
    for(std::size_t i=0;i<world.dome_domains.size();++i) {
        const auto& box=world.dome_domains[i];
        if(p[0]>=box.min.x && p[0]<box.max.x && p[2]>=box.min.z && p[2]<box.max.z)
            return int(i);
    }
    return fallback;
}
bool aircraft_body(const MissionActor& a,const FlightWorld& world,bool orbital_scene=false) {
    return (!world.space || orbital_scene) && world.retail && (a.actor_class==1 || a.actor_class==3)
        && a.arn_collision && steering::urban_environment_body(a.steering.type);
}
steering::Vector aircraft_body_half(const MissionActor& a) {
    auto half=to_integer(a.collision_half);
    for(auto& extent:half)extent=std::min(extent,4000)*256;
    return half;
}
bool advance_aircraft_body(const MissionActor& a,const FlightWorld& world,int ticks,
                           steering::Vector& position,steering::Vector& fraction,steering::Vector& velocity,
                           steering::Vector drift={}) {
    const auto half=aircraft_body_half(a);
    int contacts=0;
    while(ticks>0 && velocity!=steering::Vector{} && contacts<8) {
        steering::Vector raw{};
        for(int i=0;i<3;++i)raw[i]=std::int32_t(std::uint32_t(position[i])*256+fraction[i]);
        const auto hit=world.retail->sweep(mission_region(world,position),raw,velocity,ticks,half,true);
        const int elapsed=std::clamp(hit.tick,0,ticks);
        steering::advance_position(position,fraction,velocity,elapsed);
        ticks-=elapsed;
        if(hit.tick>elapsed)break;
        ++contacts;
        velocity=steering::aircraft_contact_velocity(velocity,hit.normal,a.hull<0,drift);
        if(a.lethal_stage && a.hull<0)break;
        if(a.steering.type==237)velocity={};
    }
    return contacts!=0;
}
steering::Vector position_at(const MissionActor& actor,int when,steering::Vector* low=nullptr) {
    const auto& c=actor.steering;
    if (c.road.active) {
        auto p=c.road.position, fraction=c.road.fraction;
        steering::advance_position(p,fraction,c.road.velocity,when-c.road.previous_clock);
        if(low)*low=fraction;
        return p;
    }
    if(!c.active) {
        if(low)*low={};
        return to_integer(actor.position);
    }
    auto p=c.position, fraction=c.fraction;
    steering::advance_position(p,fraction,c.motion.velocity,when-c.last_clock);
    if(low)*low=fraction;
    return p;
}
// 800deedc confines flight goals to the aircraft's current dome.
void clamp_city_course(const FlightWorld& world,int region,steering::Vector& destination,bool pilot=false) {
    const auto& bounds=world.dome_domains.empty()?world.domain:world.dome_domains[region];
    if(pilot)limit_city_goal(bounds,destination);
    else for(int axis:{0,2}) {
        const int lo=int(axis==0?bounds.min.x:bounds.min.z);
        const int hi=int(axis==0?bounds.max.x:bounds.max.z);
        if(destination[axis]<lo)destination[axis]=lo+1;
        if(destination[axis]>hi)destination[axis]=hi-1;
    }
    const int floor=world.region_ground_height?
        world.region_ground_height(region,destination[0],destination[2]):
        world.ground_height(destination[0],destination[2]);
    destination[1]=std::max(floor,std::min(destination[1],int(bounds.max.y)));
}
void sync_pilot(MissionActor& actor,int player,int when) {
    auto& p=actor.duel;
    const auto& c=actor.steering;
    p.role=aircraft_role(actor,player);
    p.skill=c.departure; p.state=c.state; p.hull=actor.hull;
    p.cruise=c.motion.cruise; p.maximum=c.motion.maximum; p.period=c.motion.period;
    p.command=(actor.order==2 || (actor.order==3 && c.command==2))?(actor.defender_leader==actor.id?21:6):actor.order==55?23:
              actor.order==4?8:actor.order==35?14:actor.order==8?4:actor.order==3?7:actor.order==48?16:0;
    p.position=position_at(actor,when);
    p.velocity=c.active?c.motion.velocity:to_integer(flight_math::scale(actor.velocity,1/velocityScale));
    p.orientation=c.orientation;
}
steering::Vector movement_destination(const MissionActor& mover,const MissionActor& target,int when) {
    auto result=position_at(target,when);
    if(mover.order==55 && !mover.ground_mode)
        for(int axis=0;axis<3;++axis)result[axis]+=mover.move_offset[axis];
    return result;
}
bool road_command(int order) {
    return order==2 || order==3 || order==4 || order==8 || order==35 || order==48 || order==55;
}
bool aircraft_move(int order) {
    return order==4 || order==35 || order==48 || order==55;
}
}
void Scenario::reserveLandingPad(MissionActor& a,steering::Vector destination) {
    std::vector<steering::Vector> occupied;
    for(const auto& peer:actors)if(peer.active && peer.id!=a.id && peer.steering.landing_pad_active)
        occupied.push_back(peer.steering.landing_pad);
    a.steering.landing_pad=steering::reserve_landing_pad(destination,a.steering.landing_spacing,occupied);
    a.steering.landing_pad_active=true;
}
void Scenario::resolveAttackSide(MissionActor& actor,steering::Vector origin) {
    // MAING 800a2040 walks the MOB chain in order. Equal distances keep the
    // first eligible record. The ground controller rejects a self result.
    int selected=-1;
    std::int64_t best=0;
    for(const auto& candidate:actors) {
        if(!candidate.active || objects[candidate.id].kind<0) continue;
        const int cls=candidate.actor_class;
        int side=candidate.side;
        if(cls==6 || cls==16) {
            if(!(actor.attack_side_selector&4)) continue;
            if(cls==16) {
                const int mask=candidate.steering.placed_flags&15;
                side=mask==1?0:mask==2?1:mask==4?2:mask==8?3:mask;
            }
        }
        if(side!=(actor.attack_side_selector&3)) continue;
        const auto p=to_integer(candidate.position);
        const auto x=std::abs(std::int64_t(p[0])-origin[0]);
        const auto y=std::abs(std::int64_t(p[1])-origin[1]);
        const auto z=std::abs(std::int64_t(p[2])-origin[2]);
        const auto least=std::min({x,y,z});
        const auto distance=x+y+z-least+least/4;
        if(selected<0 || distance<best) {selected=candidate.id;best=distance;}
    }
    if(actor.actor_class==4 && selected==actor.id) selected=-1;
    actor.target=selected;
    actor.order=selected<0?0:2;
    if(pilot_orders(actor))issue_order(actor);
}

std::optional<CameraView> Scenario::scriptedView() const {
    if(!view_mode || !steering_tables_ || viewpoint<0 || view_target<0) return std::nullopt;
    const auto& camera=actors.at(viewpoint);
    const auto& target=actors.at(view_target);
    if(!camera.active) return std::nullopt;
    // Script keys use the integral PAL clock. A rounded steering update
    // may already be one tick ahead of it. Sample both ends of the view
    // at the key time without moving the actors or rerunning their AI.
    const int now=int(source_clock());
    auto sample=[this,now](const MissionActor& actor) {
        const auto& c=actor.steering;
        // At a field boundary the timed suit can already publish the next
        // tick. Use the position at its body callback for the scripted view.
        const auto* body=shot_?shot_->body:nullptr;
        if(body && actor.ground_motion_active && actor.ground_spawn_ready &&
           (actor.model==3933 || actor.model==3942) && c.active && !c.road.active &&
           actor.ground_spawn_clock-shot_start_==body->appearance && c.last_clock==now &&
           std::binary_search(body->offsets,body->offsets+body->count,now-actor.ground_spawn_clock) &&
           position_at(actor,now+1)==flight_math::fixed(actor.position))
            return c.position;
        const bool aircraft=c.active && (actor.actor_class==1 || actor.actor_class==3);
        const int updated=c.road.active?c.road.previous_clock:c.last_clock;
        if((c.road.active || aircraft) && updated==now+1 &&
           (c.road.active?c.road.position:c.position)==flight_math::fixed(actor.position))
            return position_at(actor,now);
        return flight_math::fixed(actor.position);
    };
    const auto aim=movie_draw_aim_?*movie_draw_aim_:
        (target.active || objects[target.id].kind==-2?sample(target):flight_math::fixed(target.spawn));
    return scripted_camera(*steering_tables_,sample(camera),aim,
                           camera.actor_class,objects[camera.id].placement_flags==1,view_mode,view_offset);
}

void Scenario::steer(double dt, const FlightWorld* world) {
    using namespace flight_math;
    updateDefenseOrders();
    const bool city=world && !world->space && world->retail && world->ground_height;
    const bool orbital=world && world->space && world->retail;
    const bool controlled=city || orbital;
    // Sample urban visibility once per simulation field, before the shared
    // callback queue advances any aircraft. Extra draws never affect AI.
    if(city && steering_tables_)for(auto& a:actors)
        if(queued_aircraft(a,*world))prepare_aircraft(a,*world);
    if(controlled && steering_tables_)steer_all_ground_turrets(*world,int(std::lround(clock*1040)));
    for(auto& a:actors) {
        if(!a.active) {
            street_signals_.release(a.steering.road);
            a.steering.active=false;a.steering.crash.active=false;a.steering.road={};a.ground_motion_active=false;continue;
        }
        if (a.id==player_id && !cinematic) continue;
        if(a.order==32 && (a.actor_class!=1 && a.actor_class!=3))
            resolveAttackSide(a,to_integer(a.position));
        // PAL 800a29e8 can queue a group order on a falling aircraft.
        // The active lethal command still dispatches to 8007aa28 at
        // 80073c78, even when the pending order has changed.
        if (a.death_until || a.lethal_stage==3) {
            // PAL 800772f4 checks the transport timer on the pilot's
            // next turn. Visibility can space those turns 250 clocks apart.
            auto& c=a.steering;
            const bool roll=city && steering_tables_ && (!cinematic || movie_transport(a)) && custom_required<0 &&
                (a.actor_class==1 || a.actor_class==3) && a.lethal_stage==3 &&
                c.active && c.crash.active && c.state==26 && aircraft_role(a,player_id)==14;
            const int due=roll?c.next_callback:a.death_until;
            if(a.death_until && due>=a.death_until && int(std::lround(clock*1040))>=due) {
                const auto previous=action_clock_;
                if(roll) {c.state=21;action_clock_=due;}
                a.death_until=0;a.active=false;a.destroyed=true;a.hull=0;a.lethal_stage=0;removePlaced(a);
                if(objects[a.id].team>=0)updateTeam(objects[a.id].team,a.id,false);
                action_clock_=previous;
            } else if(controlled && steering_tables_ && a.actor_class!=16) steer_crash(a,*world);
            continue;
        }
        if(city && steering_tables_ && queued_aircraft(a,*world)) {
            // The queue already consumed every due callback. Integrate its
            // final velocity to the field boundary without resampling view.
            if(!a.disabled)a.steering.crash.active=false;
            steer_aircraft(a,*world,int(std::lround(clock*1040)),true);
            continue;
        }
        if (orbital && steering_tables_ && ((a.scripted_asteroid() && a.lethal_stage) || a.orders.ready())) {
            steer_aircraft(a,*world);
            continue;
        }
        if (a.disabled && (a.actor_class==1 || a.actor_class==3)) {
            if (controlled && steering_tables_) steer_aircraft(a,*world);
            continue;
        }
        if (a.order==13 && controlled && steering_tables_ && (a.actor_class==1 || a.actor_class==3)) {
            steer_crash(a,*world);
            continue;
        }
        a.steering.crash.active=false;
        if(a.actor_class==5 && controlled && steering_tables_)continue;
        if(a.actor_class==4 && (a.model==3933 || a.model==3942) && city && steering_tables_) {
            const int target=live(a.ground_mode?a.ground_target:a.target);
            if(steer_ground_motion(a,target<0?nullptr:&actors[target],*world,
                                   !a.ground_mode && a.order==0))continue;
        }
        if(a.actor_class==4 && city && steering_tables_ && a.steering.type==133 && a.turret_initialized) {
            // A falling OffRoad parent binds its Attack target at the
            // first driving callback (800b77b4). Its child can wake sooner.
            if(a.order==2 && (a.ground_mode!=22 || a.ground_start_phase==2))
                a.opportunistic_target=live(a.target);
            if(!a.ground_mode || a.ground_mode==3)steer_paired_turret(a,int(std::lround(clock*1040)));
        }
        if(a.actor_class==4 && city && steering_tables_ && !a.ground_mode &&
           (!a.ground_spawn_road || !a.order) && !a.steering.road.active && !road_command(a.order) &&
           a.model!=3933 && a.model!=3942 && steer_ground_motion(a,nullptr,*world,true))continue;
        if(a.actor_class==4 && city && steering_tables_ && a.ground_mode) {
            if(a.ground_mode==3) {a.velocity={};continue;}
            const int now=int(std::lround(clock*1040));
            if(a.order==48 && now>=a.next_opportunistic_clock) {
                auto traffic=road_traffic(a.id,now);
                const auto* target=traffic.nearby_target(to_integer(a.position));
                a.opportunistic_target=target?target->id:-1;
                a.next_opportunistic_clock=now+60;
            }
            if(a.steering.type==133 && a.turret_initialized)steer_paired_turret(a,now);
            const int target=live(a.ground_target);
            if(a.ground_mode==22 && steer_ground_motion(a,target<0?nullptr:&actors[target],*world))continue;
            if(target<0)continue;
            if(a.ground_mode==30 && steer_ground_return(a,actors[target],*world))continue;
            if(target==a.id) {a.velocity={};continue;}
            steer_other(a,actors[target],dt,world);
            continue;
        }
        if(a.actor_class==15 && a.model==2927 && city && steering_tables_) {steer_raptor(a,*world,int(std::lround(clock*1040)));continue;}
        if(a.actor_class==12)continue; // Script deadlines precede camera callbacks.
        if(a.order==0 && controlled && steering_tables_ && (a.actor_class==1 || a.actor_class==3)) {
            // Idle actors retain the callback scheduled at construction. A
            // later MoveTo/Attack waits for that deadline instead of creating
            // a new immediate callback (visible in Movie8's15000/16000 setup).
            steer_aircraft(a,*world);
            continue;
        }
        auto& controller=a.steering;
        const bool aircraft=a.actor_class==1 || a.actor_class==3;
        const bool waypoint=aircraft_move(a.order);
        const bool formation=a.order==3 && controller.motion.family!=4;
        const bool attack=a.order==2 && a.target>=0 && objects[a.target].kind!=-2;
        if(controlled && steering_tables_ && aircraft && controller.type>=0 &&
           (waypoint || formation || attack || a.order==8 || a.order==32)) {
            // Pending commands and random group choices belong to the AI
            // callback, not the enclosing simulation field.
            steer_aircraft(a,*world);
            continue;
        }
        if(city && a.actor_class==4 && controller.road.active && !a.order) {
            auto& road=controller.road;
            road.advance_clock(int(std::lround(clock*1040)));
            a.position=world_vec(road.position);a.velocity=world_vec(road.velocity,velocityScale);
            a.yaw=road.yaw*tau/65536;
            continue;
        }
        if(a.target<0)continue;
        const auto target=live(a.target);
        controller.chosen=target;
        if(target<0 || (target==a.id && a.order!=48))continue;
        auto& b=actors[target];
        controller.active=false;
        const bool infantry=a.model==3933 || a.model==3942;
        if (city && steering_tables_ && a.actor_class==4 && !infantry &&
            road_command(a.order) && steer_road(a,b,*world)) continue;
        steer_other(a,b,dt,world);
    }
    if(city && steering_tables_)steer_civilians(world->region,int(std::lround(clock*1040)));
    advance_rounds(world);
}

void Scenario::orderTeamDefend(int team,int target,int code) {
    if (team<0 || target<0 || objects.at(team).kind!=-5) return;
    auto& order=defense_orders_[team];
    order.target=target;order.code=code;
    order.pending=true;
}

void Scenario::updateDefenseOrders() {
    for (auto& [team_id, order]:defense_orders_) {
        const auto& team=objects[team_id];
        if (team.leader<0 || team.members.empty()) continue;
        const bool redistribute=order.pending || order.leader!=team.leader;
        for (int id:team.members) {
            const bool added=std::find(order.roster.begin(),order.roster.end(),id)==order.roster.end();
            if (!redistribute && !added) continue;
            auto& actor=actors[id];
            actor.defender_leader=-1;
            // 800a4694 distributes internal commands 8, 7 and 20 at the team callback.
            actor.order=id==team.leader?(order.code==2?2:4):3;
            actor.epp_attack=false;
            actor.target=id==team.leader?order.target:team.leader;
            issue_order(actor);
            actor.steering.team_formation_generation=id!=team.leader && actor.actor_class!=4 ? actor.order_generation : 0;
        }
        if(redistribute && order.code==2) {
            // 800a4578 registers the team's explicit targets, then adds ten
            // to each existing threat node before the stable strength sort.
            for(int enemy:members(order.target)) {
                if(!actors[enemy].active || actors[enemy].side==actors[team.leader].side)continue;
                addAggressor(team.leader,enemy);addAggressor(team_id,enemy);
            }
            std::vector<int> targets;
            for(int enemy:members(order.target))
                if(objects[order.target].kind!=-1 || actors[enemy].active)targets.push_back(enemy);
            steering::boost_threats(aggressors[team_id],targets,10);
        }
        order.roster=team.members;
        order.leader=team.leader;
        order.pending=false;
        // 8007b6c4/800a426c releases the whole interceptor flight.
        std::vector<int> interceptors;
        for(int id:team.members) {
            const int lead=actors[id].defender_leader;
            if(lead>=0 && std::find(interceptors.begin(),interceptors.end(),lead)==interceptors.end())
                interceptors.push_back(lead);
        }
        for(int id:interceptors) {
            const auto& interceptor=actors[id];
            if(interceptor.active && !interceptor.disabled && objects[id].team==team_id &&
                interceptor.target>=0 && actors[interceptor.target].active)continue;
            std::vector<steering::Defender> flight;
            for(int wing:team.members) {
                const auto& member=actors[wing];
                flight.push_back({wing,member.actor_class,member.combat_strength,0,member.target,member.defender_leader});
            }
            steering::release_defenders(flight,team.leader,id);
            for(const auto& d:flight) {
                auto& member=actors[d.id];member.defender_leader=d.leader;
                if(d.assigned) {member.order=3;member.target=d.pending_target;issue_order(member);
                    member.steering.team_formation_generation=member.order_generation;}
                else member.target=d.target;
            }
        }
        auto merge=[&](int protected_id) {
            auto found=aggressors.find(protected_id);
            if (found==aggressors.end() || protected_id==team_id) return;
            steering::merge_threats(aggressors[team_id],found->second,
                [&](int id){return actors[id].active;});
        };
        if(order.code==49) {
            if (objects[order.target].kind==-5) merge(order.target);
            else for (int id:members(order.target)) if (actors[id].active) merge(id);
        }
        auto& threats=aggressors[team_id];
        steering::rank_threats(threats,[&](int id){return actors[id].combat_strength;});
        auto region=[&](const MissionActor& actor) {
            const auto p=to_integer(actor.position);
            if(world_ && (world_->space || !world_->dome_domains.empty()))return mission_region(*world_,p);
            if(steering_tables_)for(std::size_t i=0;i<steering_tables_->roads.regions.size();++i) {
                const auto& r=steering_tables_->roads.regions[i];
                if((p[0]>>14)>=r.x0 && (p[0]>>14)<r.x0+r.width &&
                   (p[2]>>14)>=r.z0 && (p[2]>>14)<r.z0+r.height)return int(i);
            }
            return -1;
        };
        for(const auto& threat:threats) {
            const auto& enemy=actors[threat.actor];const auto& leader=actors[team.leader];
            if(!enemy.active || enemy.side==leader.side || region(enemy)!=region(leader))continue;
            const auto delta=flight_math::sub(enemy.position,leader.position);
            const int range=world_ && world_->space?1000000:100000;
            if(!steering_tables_ || steering::distance(to_integer(delta))>=range)continue;
            std::vector<steering::Defender> defenders;
            for(int id:team.members) {
                const auto& member=actors[id];
                if(!member.active || member.disabled)continue;
                defenders.push_back({id,member.actor_class,member.combat_strength,
                    member.order==2?(member.defender_leader==id?21:6):0,member.target,member.defender_leader});
            }
            const bool available=steering::allocate_defenders(defenders,team.leader,enemy.id,
                enemy.id==player_id?10:enemy.combat_strength);
            for(const auto& d:defenders) {
                auto& member=actors[d.id];member.defender_leader=d.leader;
                if(d.assigned) {member.order=2;member.epp_attack=false;member.target=d.pending_target;issue_order(member);}
                else member.target=d.target;
            }
            if(!available)break;
        }
    }
}

static void reset_crash_turn(MissionActor& a,const FlightWorld& world) {
    auto& c=a.steering;
    // MAING80073794 command1 resets hull at each AI callback, not on
    // every simulation field after one stale deadline. Hits can deliver
    // original overkill between callbacks (80074bdc).
    a.hull=-1;
    c.motion.period=world.space?std::max(1,c.motion.period):(c.visible?1:5);
    c.motion.interval=(world.space?100:50)*c.motion.period;
    c.next_callback+=c.motion.interval;
}

void Scenario::steer_crash(MissionActor& a,const FlightWorld& world) {
    auto& c=a.steering;
    auto& crash=c.crash;
    const int now=std::lround(clock*1040);
    if (!c.active) {
        c.active=true;c.motion=c.initial;c.position=to_integer(a.position);c.fraction={};
        c.motion.velocity=to_integer(flight_math::scale(a.velocity,1/velocityScale));
        c.motion.yaw=std::int16_t(std::lround(a.yaw*65536/tau));
        c.orientation=steering::body_matrix(*steering_tables_,c.motion.bank,c.motion.pitch,c.motion.yaw);
        c.last_clock=c.next_callback=now;
    }
    auto advance=[&](int until) {
        steering::advance_position(c.position,c.fraction,c.motion.velocity,until-c.last_clock);
        c.last_clock=until;
    };
    if(a.ship_section() && a.death_until) {
        // 80077ae8 subtracts four fixed-point units on each sinking tick.
        while(c.next_callback<=now) {
            advance(c.next_callback);
            c.motion.velocity[1]-=4;
            c.next_callback+=50;
        }
        advance(now);
        a.position=flight_math::world_vec(c.position);
        a.velocity=flight_math::world_vec(c.motion.velocity,velocityScale);
        return;
    }
    // The previous completed draw governs a falling fighter's gravity.
    // The first visible picture still uses the incoming velocity.
    const BodyTiming* fall=cinematic && custom_required<0 && shot_ && shot_->fall &&
        c.activation_clock-shot_start_==shot_->fall->appearance &&
        a.order==13 && !a.lethal_stage && !world.space && aircraft_role(a,player_id)==15?
        shot_->fall:nullptr;
    if (!crash.active && c.next_callback<=now) {
        const int when=std::max(c.last_clock,c.next_callback);
        advance(when);
        // The scripted crash samples its spin on the pilot deadline.
        unsigned spin=0;
        if(fall)for(unsigned i=0;i<fall->preceding;++i)steering::next_random(spin);
        steering::start_crash(crash,aircraft_role(a,player_id),c.type,when,world.space,
            {c.motion.pitch,c.motion.yaw,c.motion.bank},fall?spin:steering_random_,a.death_until!=0);
        a.mission_wreck=true;actorConditionChanged(34,a.id);
        c.chosen=c.reference=-1;c.command=13;c.state=27;
        c.next_callback=when+(world.space?100:50)*std::max(1,c.motion.period);
    }
    if (crash.active) while(now>=c.next_callback) {
        reset_crash_turn(a,world);
    }
    auto sweep_to=[&](int until) {
        const int ticks=until-c.last_clock;
        if (crash.active && a.hull<0 && ticks>0 && (world.space || aircraft_body(a,world))) {
            steering::Vector raw{},half{};
            for (int i=0;i<3;++i) raw[i]=std::int32_t(std::uint32_t(c.position[i])*256+c.fraction[i]);
            half=world.space?to_integer(flight_math::scale(a.collision_half,256)):aircraft_body_half(a);
            const int region=mission_region(world,c.position);
            const auto hit=world.retail->sweep(region,raw,c.motion.velocity,ticks,half,false);
            if (hit.tick<=ticks) {
                advance(c.last_clock+std::max(0,hit.tick));
                a.position={double(c.position[0]),double(c.position[1]),double(c.position[2])};
                c.motion.velocity=steering::aircraft_contact_velocity(c.motion.velocity,hit.normal,true);
                a.velocity=flight_math::world_vec(c.motion.velocity,velocityScale);
                // 80075444 receives the real environment contact; 800a2c78 clears
                // the MOB active flag after the crash has already set its hull negative.
                a.destroyed=true;a.active=false;a.hull=0;a.lethal_stage=0;c.state=21;removePlaced(a);
                if(objects[a.id].team>=0)updateTeam(objects[a.id].team,a.id,false);
                return false;
            }
        }
        advance(until);
        return true;
    };
    if(fall && crash.active) {
        const auto end=fall->offsets+fall->count;
        auto next=std::upper_bound(fall->offsets,end,c.last_clock-c.activation_clock);
        for(;next!=end && c.activation_clock+*next<=now;++next) {
            const int when=c.activation_clock+*next;
            if(!sweep_to(when))return;
            steering::step_crash(*steering_tables_,crash,when,next!=fall->offsets,
                                 c.motion.velocity,c.orientation);
        }
    }
    if(!sweep_to(now))return;
    a.position={double(c.position[0]),double(c.position[1]),double(c.position[2])};
    if (crash.active) {
        int radius=0;
        if (model_scales_) {
            const auto it=model_scales_->find(a.model);
            if (it!=model_scales_->end()) radius=it->second*0x125c>>8;
        }
        if (world.space) c.visible=orbital_view_.classify(c.position,radius,c.visible_depth);
        else if (has_steering_view_) c.visible=steering_view_.drawable_visible(c.position,radius);
        if(!fall)steering::step_crash(*steering_tables_,crash,now,c.visible,c.motion.velocity,c.orientation);
        c.motion.pitch=crash.angles[0];c.motion.yaw=crash.angles[1];c.motion.bank=crash.angles[2];
    }
    a.yaw=c.motion.yaw*tau/65536;
    a.velocity={c.motion.velocity[0]*velocityScale,c.motion.velocity[1]*velocityScale,c.motion.velocity[2]*velocityScale};
}

bool Scenario::queued_aircraft(const MissionActor& a,const FlightWorld& world) const {
    if(world.space || !a.active || a.death_until || (a.id==player_id && !cinematic) ||
       (a.actor_class!=1 && a.actor_class!=3))return false;
    if(a.sinking.owner>=0)return true;
    if(a.lethal_stage)return a.lethal_stage<3;
    if(a.disabled || a.orders.ready())return true;
    if(a.order==13)return false;
    if(a.order==0 || a.order==32)return true;
    const auto& c=a.steering;
    const bool waypoint=aircraft_move(a.order);
    const bool formation=a.order==3 && c.motion.family!=4;
    const bool attack=a.order==2 && a.target>=0 && objects[a.target].kind!=-2;
    return c.type>=0 && (waypoint || formation || attack || a.order==8);
}

void Scenario::prepare_aircraft(MissionActor& a,const FlightWorld& world) {
    using namespace flight_math;
    auto& controller=a.steering;
    const int now=int(std::llround(clock*1040));
    if (!world.space && has_steering_view_ && model_scales_) {
        const auto shape=model_scales_->find(a.model);
        if (shape!=model_scales_->end()) {
            const int radius=shape->second*0x125c>>8;
            // Before the first draw, city aircraft still have their initial
            // offscreen flags. Both city entry cameras retain them through
            // the 150 deadline. Movies have a separate startup batch.
            const bool loading=(cinematic && controller.next_callback<=200) ||
                               ((entry==Entry::tracking || entry==Entry::chase) &&
                                controller.next_callback<=150);
            // A moving escort that enters the frustum on a due field still
            // takes its pending callback at the previous visibility rate.
            const bool pending=cinematic && a.order==3 && a.id==view_target &&
                controller.active && !controller.visible && controller.next_callback<=now;
            // A transport approaching a group also finishes its due move
            // at the old rate when the camera pans away. The next field
            // can switch it from 50 to 250 clocks (PAL 29750 / 29800).
            const bool leaving=cinematic && controller.active && controller.visible &&
                controller.motion.family==3 && a.order==4 && a.target>=0 &&
                objects[a.target].kind==-1 && controller.next_callback<=now;
            controller.visible=leaving || (!pending && !loading &&
                steering_view_.drawable_visible(to_integer(a.position),radius));
            // At a cut the last completed PAL draw may precede the host
            // frustum by several fields. Use the observed callback period
            // only at the matching pilot deadline, never to cull graphics.
            if(shot_ && shot_->flight && controller.active && controller.next_callback<=now) {
                const int age=controller.next_callback-controller.activation_clock;
                controller.visible=shot_->flight->visible(a.id,age,controller.visible);
                if(const auto* step=shot_->flight->find(a.id,age))
                    controller.visible=step->preceding!=PilotDraw::slow;
            }
        }
    }
    if(!controller.active) {
        a.guns={};
        a.guns.role=controller.initial.family==1?15:14;
        a.guns.skill=controller.departure;
        a.guns.profile=controller.profile_flags;
        if(steering::guided_type(a.guns.profile))a.guns.missiles=20;
        // 800714d0..80071524 also initializes +388 on tugs without
        // launchers. The same word gates EPP replies.
        if(pilot_orders(a) && !world.space && steering::tug_type(controller.type))
            a.guns.secondary_ready_at=controller.type==247?16000:32000;
        for (unsigned gun=0;gun<controller.weapons.size();++gun) {
            const auto mount=steering_tables_->mounts.find({a.hierarchy,gun});
            if (mount==steering_tables_->mounts.end() || !(controller.weapons[gun]&3)) break;
            a.guns.mounts[gun]=(controller.weapons[gun]&65535)|(unsigned(mount->second.local_x)<<16);
        }
        controller.motion=controller.initial;controller.position=to_integer(a.position);controller.fraction={};
        controller.separation_position=controller.position;
        if(urbanTests())a.pilot_region=pilotRegion(controller.position);
        controller.motion.velocity=to_integer(scale(a.velocity,1/velocityScale));
        controller.motion.yaw=std::int16_t(std::lround(a.yaw*65536/tau));
        if(controller.command!=-1)controller.parked=false;
        if(controller.activation_clock<0)controller.last_clock=controller.next_callback=now;
        // Damage may arrive before the pilot's first scheduled turn.
        if(!(pilot_body(a) && a.lethal_stage==1 && controller.state==21))controller.state=0;
        controller.active=true;
        controller.orientation=steering::heading_matrix(*steering_tables_,controller.motion.yaw);
    }
}

void Scenario::approach_attack(MissionActor& a,const MissionActor& b,int when,
                               const steering::Vector& origin,const steering::Vector& destination) {
    // 800b86cc clears the road latch on accepting a new command.
    // Aircraft clear it on acquisition, including a group replacement.
    if(a.actor_class==4 && a.steering.generation!=a.order_generation) {
        a.steering.generation=a.order_generation;
        objects[a.id].flags&=~8;
    }
    // 8007b50c, 8007b7f4, 8007bbbc, 800b9510 and 800bea14 use 80021394 and
    // latch MOB+8 bit 3 on the first callback below 100000.
    if((objects[a.id].flags&8) || steering::distance({origin[0]-destination[0],
            origin[1]-destination[1],origin[2]-destination[2]})>=100000)return;
    const auto previous=action_clock_;
    action_clock_=when;
    attacked(a.id,b.id);
    action_clock_=previous;
    if(a.side!=b.side) {
        addAggressor(b.id,a.id,when);
        if(objects[b.id].team>=0)addAggressor(objects[b.id].team,a.id,when);
    }
    objects[a.id].flags|=8;
}

// The struck pilot advances the whole hull. Copy the breakup state to
// the others so their last callback survives removal or reuse of the owner.
void Scenario::sink_section(MissionActor& a,int when) {
    auto& ship=a.sinking;
    const int index=a.steering.type-233;
    const int before=ship.state;
    int visible=0;
    if(index==ship.owner && before==31)
        for(int id:a.hull_sections)visible+=int(actors[id].steering.visible);
    ship.step(index,when,visible,[&]{steering::next_random(steering_random_);});
    if(index==ship.owner) {
        for(int id:a.hull_sections) {
            auto& part=actors[id];
            if(!part.active || part.sinking.owner!=index)continue;
            auto& c=part.steering;
            part.hull=-1;
            part.mission_wreck=id==a.id && ship.state!=21;
            c.state=ship.state;
            if(id!=a.id)part.sinking=ship;
            if(before==30) {
                // Apply the impulse at the owner's deadline. A slower
                // neighbour still has distance to cover at its old speed.
                if(c.last_clock<when) {
                    steering::advance_position(c.position,c.fraction,c.motion.velocity,when-c.last_clock);
                    c.last_clock=when;
                }
                c.motion.velocity[1]-=4;
                part.position=flight_math::world_vec(c.position);
                part.velocity=flight_math::world_vec(c.motion.velocity,velocityScale);
            }
        }
    }
    if(ship.registered[index])return;
    a.active=false;
    a.destroyed=true;
    a.sinking={};
    const auto previous=action_clock_;
    action_clock_=when;
    removePlaced(a);
    action_clock_=previous;
    if(objects[a.id].team>=0)updateTeam(objects[a.id].team,a.id,false);
}

void Scenario::steer_aircraft(MissionActor& a,const FlightWorld& world,int until,bool prepared) {
    using namespace flight_math;
    if(!prepared)prepare_aircraft(a,world);
    auto& controller=a.steering;
    const int now=until>=0?until:int(std::llround(clock*1040));
    steering::OrbitalTiming orbital;
    if (world.space) {
        orbital.view=&orbital_view_;
        // The tracking camera also drives near/far callback timing while
        // the player is in another sector (MAING 80072508).
        orbital.player=cinematic || view_mode?orbital_view_.eye:to_integer(actors[player_id].position);
        if (model_scales_) {
            auto model=model_scales_->find(a.model);
            if (model!=model_scales_->end())
                orbital.radius=int(std::int64_t(model->second*0x125c>>8)*a.drawable_scale/256);
        }
    }
    // The original orbital AI reads the preceding drawable visibility/depth,
    // not a fresh cull at its interpolated callback position. Keep that render
    // sample on the simulation field clock so extra draws cannot change AI.
    if(world.space)controller.visible=orbital_view_.classify(to_integer(a.position),orbital.radius,controller.visible_depth);
    std::function<void(int)> body_advance;
    // Original orbital films also register the capped aircraft body.
    // MAING 80075444 reflects velocity relative to the orbital drift.
    if(aircraft_body(a,world,cinematic && custom_required<0))body_advance=[&](int ticks) {
        if(!a.active)return;
        // The environment body advances between AI deadlines as well as to
        // the end of the field. Negative-hull contact finalizes the aircraft.
        const auto drift=world.space?relative_motion:steering::Vector{};
        if(advance_aircraft_body(a,world,ticks,controller.position,controller.fraction,controller.motion.velocity,drift)
            && a.lethal_stage && a.hull<0) {
            controller.state=21;a.active=false;a.destroyed=true;a.hull=0;a.lethal_stage=0;
            removePlaced(a);
            if(objects[a.id].team>=0)updateTeam(objects[a.id].team,a.id,false);
        }
    };
    const bool falling=a.lethal_stage==3 && !a.death_until && !world.space &&
        controller.state==27 && controller.crash.active && pilot_orders(a) && aircraft_role(a,player_id)==15;
    auto turn=[&](int when) {
        auto& m=controller.motion;
        if(!a.active)return;
        // 80072740..80072794 notify before the next pilot command.
        if(urbanTests()) {
            int next=pilotRegion(controller.position);
            if(a.pilot_region>=0 && next!=a.pilot_region) {
                // 80072768 unregisters a pending request before calling
                // 8007f0b0 with its destination and notifying the script.
                if(a.watched_gate>=0 && world.retail) {
                    next=world.retail->gates.at(a.watched_gate).destination;
                    a.watched_gate=-1;
                }
                regionChanged(when);
            }
            a.pilot_region=next;
        }
        // 80084084 reads the neighbours' registered positions. A slow
        // pilot can go five fields or more without refreshing its entry.
        if(world.space && cinematic && custom_required<0 && a.ship_section()) {
            controller.previous_section_clock=controller.section_clock;
            controller.section_clock=when;
        }
        controller.separation_position=controller.position;
        // A different section due before the owner can still propel the ship.
        if(a.sinking.owner>=0 && (controller.type-233==a.sinking.owner || a.sinking.state)) {
            sink_section(a,when);
            return;
        }
        const bool pilot=pilot_orders(a);
        // 8007285c still walks the list on an urban transport's idle and
        // lethal turns. Ordered EPP attacks have a separate launcher.
        const bool filmed=movie_transport(a);
        // After Move, an existing city fighter still walks its threat
        // list at 8007285c. A new timed cast owns its gun draws separately.
        const bool moving=cinematic && !world.space && a.order==4 && !a.lethal_stage &&
            pilot_body(a) && aircraft_role(a,player_id)==15 && !cast_arrival(controller.activation_clock);
        const bool movie_guns=(filmed || moving) && !a.epp_attack && !(objects[a.id].flags&32);
        const bool replies=movie_guns || (pilot && !world.space && (m.family==1 || m.family==3));
        unsigned spent=0;
        auto fire_at=[&](MissionActor& foe,bool pursuit=false) {
            sync_pilot(a,player_id,when);
            const auto foe_position=position_at(foe,when);
            const auto& self=a.duel;
            // 8007c8dc and 800728e8 select 8007ec44 instead of the gun
            // dispatcher. The EPP flag survives a lethal pilot command.
            // One normal EPP leaves the craft centre directly toward the
            // target's current position, independent of gun arcs and mounts.
            if(a.epp_attack && (a.order==2 || (replies && a.lethal_stage))) {
                if(when<a.guns.secondary_ready_at)return;
                auto direction=foe_position;
                for(int i=0;i<3;++i)direction[i]-=self.position[i];
                const auto basis=steering::direction_basis(*steering_tables_,direction);
                steering::Vector velocity{};
                for(int i=0;i<3;++i)
                    velocity[i]=((40000*basis[6+i])>>14)+(world.space?world.relative_motion[i]:0);
                Round shot{world_vec(self.position),world_vec(velocity,velocityScale),4000./1040,a.id};
                shot.weapon=FlightWeapon::epp;shot.damage=1;shot.wall_half=100;shot.launch_pose=basis;
                launch_round(std::move(shot),when);
                a.guns.secondary_ready_at=when+5000;
                return;
            }
            // 8007c8c4 checks a centreline launcher before the ordinary
            // guns. A refused shot leaves the magazine and deadline intact.
            if(pursuit && foe.arn_collision && steering::guided_lock(*steering_tables_,a.guns,self,foe_position,when)) {
                const int type=steering::guided_type(a.guns.profile);
                const auto profile=world.weapon_assets.missiles.find(type);
                if(profile!=world.weapon_assets.missiles.end() && profile->second.period>0) {
                    const auto& p=profile->second;
                    const int speed=npc_missile_speed(*steering_tables_,self.velocity,p.launch_speed);
                    steering::Vector velocity{};
                    for(int i=0;i<3;++i)
                        velocity[i]=((speed*self.orientation[6+i])>>14)+(world.space?world.relative_motion[i]:0);
                    // 80094a58 halves both the life and steering limit for NPCs.
                    const int life=(world.space?p.space_life:p.urban_life)/2;
                    Round shot{world_vec(self.position),world_vec(velocity,velocityScale),life/1040.,a.id};
                    shot.weapon=FlightWeapon::missile;shot.type=type;shot.damage=p.damage;
                    shot.actor_half=(p.flags&0x400)?6000:700;shot.wall_half=100;
                    shot.launch_pose=self.orientation;shot.phase=1;shot.guide_period=p.period;
                    shot.paired_target=foe.id;
                    launch_round(std::move(shot),when);
                    a.guns.secondary_ready_at=when+5000;
                    --a.guns.missiles;
                }
            }
            const bool mounted=shot_ && shot_->cast==Cast::armed_group &&
                cast_arrival(controller.activation_clock);
            auto& gun_random=mounted?cast_random_:combat_random(a,when);
            auto start_check=[&]() -> unsigned& {
                return mounted?movement_random(when):gun_random;
            };
            auto emit=[&](const steering::GunRequest& request) {
                const auto mount=steering_tables_->mounts.find({a.hierarchy,request.slot});
                if(mount==steering_tables_->mounts.end())return false;
                const auto shot=steering::muzzle_round(*steering_tables_,mount->second,request,self.position,
                    controller.fraction,self.orientation,foe_position,gun_random);
                return emit_gun_round(a,foe.id,request,shot,world,when);
            };
            spent|=steering::fire_guns(*steering_tables_,a.guns,self.position,self.orientation,foe_position,
                when,replies?spent:0,start_check,[&] {
                    // 8007e168 reads the shooter's registration, even
                    // while the player is in a different dome.
                    const int region=world.space?world.retail->orbital_region(self.position):
                        replies?dome_at(world,self.position,world.region):world.region;
                    return world.retail->visible(region,foe_position,self.position);
                },emit);
            if(replies)controller.probe_solids&=!a.guns.forward_contact;
            else controller.probe_solids=!a.guns.forward_contact;
        };
        // 8007285c walks the current team or personal list after movement.
        // The masks from earlier gun checks still apply on the same turn.
        auto return_fire=[&] {
            if(!replies || a.disabled || (!movie_guns && a.orders.acknowledged==AircraftOrders::idle))return;
            a.guns.forward_contact=false;
            const int team=objects[a.id].team;
            const auto list=aggressors.find(team<0?a.id:team);
            if(list==aggressors.end())return;
            for(const auto& threat:list->second)
                if(actors[threat.actor].active && threat.actor!=a.id)fire_at(actors[threat.actor]);
        };
        if(pilot && a.orders.ready() && (a.orders.delivered==AircraftOrders::crash ||
                                        a.orders.delivered==AircraftOrders::fall)) {
            const bool kill=a.orders.delivered==AircraftOrders::crash;
            a.orders.accept(a.orders.delivered,true);
            const auto previous=action_clock_;
            action_clock_=when;
            if(kill) {
                // Kill is final at this retained deadline. A group loss can
                // synchronously post orders to the other, still-live pilots.
                if(world.space && a.scripted_asteroid() && world.asteroid_death)
                    world.asteroid_death(a,controller.position,when,steering_random_);
                a.hull=-1;controller.state=21;
                a.active=false;a.destroyed=true;
                removePlaced(a);
                // 80071df0 also releases a link assigned by that listener,
                // even if it already constructed another pilot in this slot.
                if(objects[a.id].team>=0)updateTeam(objects[a.id].team,a.id,false);
            } else {
                // Crash enters command 1 alive. The next turn drives the
                // wreck even if another order has now overwritten +42.
                steering::start_crash(controller.crash,aircraft_role(a,player_id),controller.type,when,world.space,
                    {m.pitch,m.yaw,m.bank},steering_random_,false);
                controller.chosen=controller.reference=-1;
                controller.command=13;controller.state=27;
                a.lethal_stage=3;a.order=13;a.target=-1;a.disabled=false;a.epp_attack=false;
                a.mission_wreck=true;
                actorConditionChanged(34,a.id);
            }
            action_clock_=previous;
            return;
        }
        if(a.lethal_stage)a.hull=-1; // 80073b44, retained command1 callback.
        // A falling fighter can still reply at 80072880. Its motion
        // belongs to steer_crash and must not advance twice.
        if(falling) {
            // 8007adcc..8007b338 tests the preceding drawn flag before
            // any random decision. The secondary puff and final test
            // are conditional on the first effect.
            if(controller.visible) {
                auto draw=[&]{return steering::next_random(steering_random_);};
                if(controller.crash.smoke_mode?draw()%1000>200:(draw()&8191)>5000) {
                    for(int i=0;i<4;++i)draw();
                    if((draw()&8191)>7000)for(int i=0;i<3;++i)draw();
                    draw();
                }
            }
            return_fire();
            return;
        }
        // 800772f4. A rolling urban transport still has a scheduled
        // pilot. The smoke decision precedes the return-fire pass and
        // the terminal breakup precedes the loss listeners.
        const bool transport=filmed || (pilot && !world.space && aircraft_role(a,player_id)==14);
        const bool fighter=pilot && !world.space && aircraft_role(a,player_id)==15;
        if(transport && a.lethal_stage==3 && controller.state==26 && a.death_until) {
            const auto effect=transport_roll(when-a.lethal_clock,controller.visible,
                                            [&]{return steering::next_random(steering_random_);});
            if(effect!=RollEffect::remove) {
                return_fire();
                return;
            }
            controller.state=21;a.active=false;a.destroyed=true;
            a.death_until=0;a.lethal_stage=0;
            const auto previous=action_clock_;action_clock_=when;
            removePlaced(a);
            if(objects[a.id].team>=0)updateTeam(objects[a.id].team,a.id,false);
            action_clock_=previous;
            return;
        }
        if(a.lethal_stage==1) {
            // A delayed crash from the preceding shot must not consume
            // the incoming pilots' draws. The victim itself can be older.
            const bool in_exchange=cast_combat() && a.lethal_in_cast && a.lethal_clock>=shot_start_;
            const bool breakup=controller.state==21 && pilot_body(a);
            controller.state=0;a.lethal_clock=when;
            const bool asteroid=world.space && a.scripted_asteroid();
            if(asteroid && world.asteroid_death)
                world.asteroid_death(a,controller.position,when,steering_random_);
            auto& random=in_exchange && !asteroid?movement_random(when):steering_random_;
            if(breakup || asteroid || !steering::aircraft_lethal_falls(aircraft_role(a,player_id),controller.type,false,random)) {
                controller.state=21;a.active=false;a.destroyed=true;
                // 800765f8 already ran at impact on a forced breakup.
                if((transport || (fighter && !breakup)) && controller.visible)
                    for(int j=0;j<50;++j)steering::next_random(random);
                a.hull=(breakup || transport || fighter)?-1:0;a.lethal_stage=0;
                // Timers armed by this loss inherit the lethal AI deadline.
                const auto previous=action_clock_;action_clock_=when;
                removePlaced(a);
                action_clock_=previous;
                if(objects[a.id].team>=0)updateTeam(objects[a.id].team,a.id,false);
            } else {
                a.lethal_stage=2;controller.state=22;
                if(transport || fighter)return_fire();
            }
            return;
        }
        if(a.lethal_stage==2) {
            const int role=aircraft_role(a,player_id);
            steering::start_crash(controller.crash,role,controller.type,when,false,
                {m.pitch,m.yaw,m.bank},steering_random_,role==14);
            a.mission_wreck=true;actorConditionChanged(34,a.id);
            a.lethal_stage=3;a.order=13;a.target=-1;++a.order_generation;
            // The prior lock survives command 1 even as a later script
            // changes the posted command and its new reference.
            if(!pilot)controller.chosen=controller.reference=-1;
            controller.command=13;controller.state=role==14?26:27;
            if(role==14)a.death_until=a.lethal_clock+5000;
            if(transport || fighter)return_fire();
            return;
        }
        auto& dodge=a.evasion;
        if(dodge.mode) {
            // MAING 80079508 retains the original order while command 11
            // runs. A new order supersedes it even with the same target.
            if(dodge.generation!=a.order_generation || a.disabled || when>dodge.end ||
               (!cinematic && entry==Entry::none)) {
                dodge.mode=0;
                controller.reference=-1;
                controller.state=0;
            } else {
                m.cruise=m.maximum;
                controller.approach_flags=0;
                controller.state=0;
                const int region=world.space?world.region:mission_region(world,controller.position);
                if(when>dodge.next) {
                    dodge.choose(*steering_tables_,controller,when,combat_random(a,when));
                    if(!world.space)clamp_city_course(world,region,dodge.goal,pilot);
                    return;
                }
                m.avoidance_force={};
                controller.probe_solids=true;
                steering::fly_toward(controller,*steering_tables_,dodge.goal,false,world.retail,region,
                                     combat_random(a,when),world.space?&relative_motion:nullptr);
                return;
            }
        }
        if(a.order==32) resolveAttackSide(a,controller.position);
        const bool changed=controller.reference!=a.target || controller.generation!=a.order_generation ||
                           (pilot && a.orders.ready());
        const bool epp=a.order==2 && a.epp_attack;
        const bool group=a.target>=0 && objects[a.target].kind==-1;
        const bool team=(pilot || epp) && a.target>=0 && objects[a.target].kind==-5;
        // The fighter at 8007b3cc drops disabled targets. The hovering
        // attack at 8007b944 keeps its lock through the next EPP volley.
        // A fresh search at 80076218/800762a8 skips disabled craft in both.
        const auto eligible=[&](int id) {
            const auto& foe=actors[id];
            if(pilot)return foe.orders.selectable(foe.active,objects[id].flags&16,epp,false);
            // A filmed exchange keeps its lock through the crash decision.
            // The next burst can still destroy a falling craft (80073b44).
            if(cinematic && !cast_combat() && a.order==2 && foe.lethal_stage && foe.steering.motion.family==1)return false;
            return foe.active && !(epp && foe.disabled);
        };
        const auto retained=[&](int id) {
            if(pilot)return !a.orders.loses_lock(m.family,epp,actors[id].active,objects[id].flags&16);
            return eligible(id) || (epp && m.family==3 && actors[id].active);
        };
        const bool lost=controller.chosen>=0 && objects[controller.chosen].kind!=-2 &&
                        (!retained(controller.chosen) || actors[controller.chosen].destroyed);
        const bool intercepting=a.order==3 && controller.command==2;
        // Losing Attack or Escort costs one turn. Keep the old target
        // and motion until the next callback, which can receive a different
        // order in the meantime. A failed search will keep retrying.
        if(pilot && !changed && lost && (a.order==2 || a.order==3) && (m.family==1 || m.family==3)) {
            a.orders.pending=true;
            // 80072880 still checks the remaining attackers while the
            // inactive primary lock waits for its replacement.
            return_fire();
            return;
        }
        // Losing a filmed attack lock consumes a callback. Both fighters
        // and transports coast until the next order acceptance. An evasion
        // or replacement order can still intervene before the group search.
        if(cinematic && !changed && group && lost && (m.family==1 || m.family==3) && a.order==2) {
            controller.chosen=controller.reference=-1;
            controller.state=0;
            return;
        }
        if(changed || ((group || team || intercepting) && lost)) {
            controller.generation=a.order_generation;
            controller.command_clock=when;
            controller.settled=false;
            controller.gate_course=false;
            a.watched_gate=-1;
            controller.reference=a.target;
            controller.command=a.order;
            controller.approach_gap=controller.approach_flags=0;
            objects[a.id].flags&=~8;
            controller.state=0;
            m.cruise=m.maximum;
            if(group && !a.disabled) {
                std::vector<steering::GroupTarget> choices;
                for(int id:members(a.target))choices.push_back({id,objects[id].kind==-2,
                    eligible(id),actors[id].destroyed});
                const bool timed=(shot_ && shot_->cast==Cast::retarget && m.family==1) ||
                    (cast_arrival(controller.activation_clock) && (cast_combat() || shot_->group_search()));
                auto& random=timed?movement_random(when):steering_random_;
                controller.chosen=steering::group_target(choices,random);
            } else if(team && !a.disabled) {
                // Teams use linked-list order, without the group random draw.
                controller.chosen=-1;
                for(int id:members(a.target))if(eligible(id) && !actors[id].destroyed) {
                    controller.chosen=id;
                    break;
                }
            } else controller.chosen=a.disabled?-1:live(a.target);
            if(pilot && !a.disabled && a.orders.ready()) {
                a.orders.accept(a.orders.delivered,controller.chosen>=0);
                if(controller.chosen>=0 && objects[controller.chosen].kind!=-2 && !retained(controller.chosen)) {
                    a.orders.pending=true;
                    return;
                }
            }
        }
        auto* tracked=controller.chosen>=0 && !a.disabled && a.order!=0 &&
                      (objects[controller.chosen].kind==-2 || retained(controller.chosen)) &&
                      controller.chosen!=a.id?&actors[controller.chosen]:nullptr;
        const bool fleeing=a.order==8 && !a.disabled;
        if(fleeing) {
            if(const int model=steering::flee_model(controller.type)) {
                a.presentation_model=model;
                return;
            }
            // 800792a0: cargo detaches and stops instead of flying away.
            if(steering::cargo_type(controller.type)) {
                m.velocity={};controller.chosen=-1;
                return;
            }
            if(!tracked) {controller.reference=-1;return;}
        }
        if (!tracked) {
            // Coast through the end of a filmed intercept after losing the lock.
            if(cinematic && a.order==2 && controller.chosen>=0 && !a.disabled)return;
            const auto drift=world.space?relative_motion:steering::Vector{};
            if(a.disabled)steering::brake_disabled(m.velocity,drift);
            else m.velocity=drift;
            if(movie_guns && !a.order)return_fire();
            return;
        }
        auto& b=*tracked;
        // 800781bc processes the newest threat to the escorted actor, but
        // only after 800739b4 has timestamped this Patrol. 80073ca8 changes
        // the current command, leaving Patrol pending for when the foe dies.
        if(controller.command==3 && controller.team_formation_generation!=a.order_generation &&
           objects[b.id].kind!=-2 && b.actor_class!=6) {
            const auto roster=aggressors.find(b.id);
            if(roster!=aggressors.end() && !roster->second.empty()) {
                const auto& foe=roster->second.front();
                if(foe.clock>controller.command_clock && foe.actor!=a.id && actors[foe.actor].active) {
                    controller.command=2;controller.chosen=foe.actor;
                    if(pilot)a.orders.accept(AircraftOrders::attack,true);
                    controller.state=0;controller.settled=false;controller.gate_course=false;a.watched_gate=-1;
                    objects[a.id].flags&=~8;
                    m.cruise=m.maximum;
                    // Switching from escort to interception also yields
                    // to the gun pass before any pursuit movement.
                    return_fire();
                    return;
                }
            }
        }
        const bool attached=aircraft_move(a.order) && steering::can_attach(controller.type,b.steering.type);
        const bool formation=controller.command==3 && controller.motion.family!=4;
        const bool attack=controller.command==2 && objects[b.id].kind>=0;
        const int target=b.id;
        auto destination=movement_destination(a,b,when);
        if(a.ship_section() && m.family==4 && aircraft_move(a.order)) {
            // 8007d2ac selects front, middle or rear. Only the middle
            // computes propulsion (80081240). Its callback publishes one
            // velocity to all three bodies at the same clock (80081390).
            if(controller.type!=234)return;
            steering::fly_toward(controller,*steering_tables_,destination,false,
                                 nullptr,0,steering_random_,world.space?&relative_motion:nullptr);
            for(int section:{0,2}) {
                const int id=ship_sections_[section];
                if(id<0)continue;
                auto& part=actors[id];
                if(!part.active || part.death_until || part.lethal_stage)continue;
                auto& c=part.steering;
                if(!c.active)prepare_aircraft(part,world);
                if(c.last_clock<when) {
                    steering::advance_position(c.position,c.fraction,c.motion.velocity,when-c.last_clock);
                    c.last_clock=when;
                }
                c.motion.velocity=m.velocity;
                part.position=world_vec(c.position);
                part.velocity=world_vec(m.velocity,velocityScale);
            }
            return;
        }
        if(fleeing) {
            if(!steering::flee_course(controller.state,controller.position,destination))return;
            if(!world.space && controller.state==20) {
                // 800deedc uses the fleeing actor's dome and the same
                // one-cell border for scripted and ordinary aircraft.
                const int region=mission_region(world,controller.position);
                clamp_city_course(world,region,destination,pilot_body(a));
            }
        }
        // Urban transports fire after moving (8007b944). Forward
        // contact suppresses the next turn's course probe at 80080ebc.
        // Fighters make their gun decision before the movement request.
        const bool transport_guns=replies && attack && m.family==3;
        controller.probe_solids=!(((cinematic && (a.order==4 ||
            (attack && m.family==3 && !world.space))) || replies) && a.guns.forward_contact);
        a.guns.forward_contact=false;
        if(attack)approach_attack(a,b,when,controller.position,destination);
        const CollisionGate* corridor=nullptr;
        int region=world.space?world.region:mission_region(world,controller.position);
        // PAL 8007b430, 8007bae0 and 800782d0. Acquire a normal lock
        // across domes, then steer to the next tunnel before fighting or
        // taking a formation slot. State 28 can overlap an initial takeoff.
        const bool team_slot=controller.team_formation_generation!=0 &&
                             controller.team_formation_generation==a.order_generation;
        const bool pursuit=pilot && !world.space && (m.family==1 || m.family==3) &&
            (attack || (formation && objects[target].kind>=0 && !team_slot));
        if(pursuit && world.dome_domains.size()>1) {
            region=dome_at(world,controller.position,region);
            const auto& gates=world.retail->gates;
            const int gate=dome_route(gates,region,dome_at(world,destination,0),int(world.dome_domains.size()));
            if(gate>=0) {
                corridor=&gates[gate];
                destination=dome_corridor(*corridor);
                // Save only on first entry. A departing craft can keep
                // state 2..5 until takeoff returns it to the gate route.
                if(!controller.gate_course) {
                    controller.gate_return_state=controller.state;
                    controller.state=28;
                }
            } else if(controller.gate_course)controller.state=controller.gate_return_state;
            // 80078318, 8007b484 and 8007bb34 register a pending
            // corridor only when a pilot changes its desired route.
            if(urbanTests() && a.watched_gate!=gate) {
                a.watched_gate=gate;
                if(gate>=0)a.watch_order=++watch_sequence_;
            }
            controller.gate_course=corridor!=nullptr;
        }
        if(formation && a.defender_leader>=0) {
            const int enemy=actors[a.defender_leader].target;
            if(enemy>=0 && actors[enemy].active)fire_at(actors[enemy]);
        }
        if (attached) {
            const auto orientation=b.steering.active?b.steering.orientation:
                steering::heading_matrix(*steering_tables_,std::lround(b.yaw*65536/tau));
            steering::tow(controller,position_at(b,when),orientation,b.steering.type,steering_random_);
            if (world.space) for (int i=0;i<3;++i) m.velocity[i]+=relative_motion[i];
            m.yaw=b.steering.active?b.steering.motion.yaw:std::int16_t(std::lround(b.yaw*65536/tau));
            return;
        }
        if(aircraft_move(a.order) && steering::tug_type(controller.type) && steering::cargo_type(b.steering.type)) {
            const auto orientation=b.steering.active?b.steering.orientation:
                steering::heading_matrix(*steering_tables_,std::lround(b.yaw*65536/tau));
            steering::approach_cargo(controller,*steering_tables_,destination,orientation,a.order==35);
        }
        // PAL accepts the command first. If still parked, the first
        // request to move on a subsequent turn actually starts departure.
        if (formation && !corridor && (pursuit || !controller.parked) &&
            (controller.state==0 || controller.state==18)) {
            steering::EscortTarget reference;
            reference.space=world.space;
            reference.team_formation=team_slot;
            reference.waypoint=objects[target].kind==-2;
            reference.active=b.active;
            reference.placement_class=b.actor_class;
            // Ground escorts use the road vehicle role (16/17). As in
            // 800781bc they never take the alternate, higher flight slot.
            reference.role=b.actor_class==4?16:aircraft_role(b,player_id);
            reference.position=destination;
            if (model_scales_) {
                const auto model=model_scales_->find(b.model);
                if (model!=model_scales_->end()) reference.radius=model->second*0x125c>>8;
            }
            const auto move=steering::escort(*steering_tables_,controller.state,controller.formation_offset,
                formation_slot_,steering_random_,controller.position,m.maximum,reference);
            if (!move.move) {return_fire();return;}
            destination=move.point;
            m.cruise=move.speed;
        }
        // Timed movie actors still take their direct target. Ordinary
        // transports refresh the list below, then try its newest attacker.
        // In the city, 8007b944 steers before 8007ee3c tests the gun arc.
        const bool movie_mounts=cinematic && !world.space && !transport_guns &&
            attack && !corridor && m.family==3;
        if(attack && !corridor && m.family==3) {
            if(!transport_guns && !movie_mounts)fire_at(b);
            const bool mutual=b.steering.motion.family==3 &&
                              (b.steering.chosen>=0?b.steering.chosen:b.target)==a.id;
            const int height=b.actor_class==6?int(b.collision_half.y)-500:0;
            const auto decision=steering::transport_attack(controller.state,a.duel.destination,
                controller.position,destination,mutual,height);
            // 8007bdbc..8007bdf8 puts the attack target on the same
            // list at intervals strictly greater than 2000 clocks.
            if(transport_guns && when>a.guns.target_refresh+2000) {
                // 800a1d24 rejects a same-side target. A successful
                // update also goes to the team at 800a201c.
                if(a.side!=b.side) {
                    addAggressor(a.id,b.id,when);
                    if(objects[a.id].team>=0)addAggressor(objects[a.id].team,b.id,when);
                }
                a.guns.target_refresh=when;
            }
            if(!decision.move) {
                if(movie_mounts)fire_at(b);
                return_fire();return;
            }
            destination=decision.point;
        } else if (attack && !corridor && (pursuit || !controller.parked) &&
                   (controller.state==0 || controller.state>=9)) {
            sync_pilot(a,player_id,when);
            sync_pilot(b,player_id,when);
            // Player class 14 is a Raptor. MAING 8007bfd0 treats role
            // 1005 as a ground target even while it is airborne.
            if(pilot && !world.space && b.id==player_id && b.actor_class==14)b.duel.role=1005;
            if (world.space) {
                for (int i=0;i<3;++i) {
                    a.duel.velocity[i]-=relative_motion[i];
                    b.duel.velocity[i]-=relative_motion[i];
                }
            }
            const int previous=controller.state;
            const bool mutual=(b.steering.chosen>=0?b.steering.chosen:b.target)==a.id;
            auto decision=steering::duel(*steering_tables_,a.duel,b.duel,mutual,when,world.space?100:50,combat_random(a,when));
            controller.state=a.duel.state;
            if (b.duel.role==15) b.steering.state=b.duel.state;
            m.cruise=a.duel.cruise;
            if (decision.requests_gun) fire_at(b,true);
            if (decision.route==steering::DuelDecision::Route::none) {return_fire();return;}
            destination=decision.point;
            if (decision.route==steering::DuelDecision::Route::terrain_clamped) {
                if (world.space) {
                    if (previous==9) return;
                } else {
                    // Break away inside the attacking pilot's dome.
                    // The player's current region can be across a tunnel.
                    if(pursuit)clamp_city_course(world,region,destination,true);
                    else {
                        const auto& bounds=world.domain;
                        for (int axis : {0,2}) {
                            const int lo=int(axis==0?bounds.min.x:bounds.min.z);
                            const int hi=int(axis==0?bounds.max.x:bounds.max.z);
                            if (destination[axis]<lo) destination[axis]=lo+1;
                            if (destination[axis]>hi) destination[axis]=hi-1;
                        }
                        destination[1]=std::clamp(destination[1],
                            int(world.ground_height(destination[0],destination[2])),int(bounds.max.y));
                    }
                    a.duel.destination=destination;
                    // 8007bfd0 stores the breakaway without moving. The
                    // pilot still visits the reply list at 80072880.
                    if(previous==9) {return_fire();return;}
                }
            }
        }
        const bool departing=pursuit && controller.state>=2 && controller.state<=5;
        if(departing)destination={};
        std::vector<steering::Neighbor> nearby;
        // 800704c4/80071d6c switch the non-transport separation list
        // while the three-section ship is present. 800723b8 and 80084100
        // link its middle, front and rear bodies in place of the target list.
        if(m.family!=3)nearby.push_back({to_integer(actors[player_id].position),false,true,0});
        const int front=ship_sections_[0];
        if(m.family!=3 && front>=0 && actors[front].active) {
            auto sections=ship_sections_;
            if(world.space && cinematic && custom_required<0) {
                // MAING 800723b8 refreshes one avoidance slot per section
                // on its pilot turn. Two carriers can alternate in a slot.
                // Read the last publication strictly before this turn. A
                // later actor in this field may still have an earlier due
                // time, and a section tied with the fighter publishes after it.
                std::array<int,3> latest{{-1,-1,-1}};
                for(const auto& other:actors) {
                    if(!other.active || !other.ship_section())continue;
                    const auto& c=other.steering;
                    int tick=c.section_clock<when?c.section_clock:c.previous_section_clock;
                    if(c.next_callback<when)tick=c.next_callback;
                    const int k=c.type-233;
                    if(tick>latest[k]){latest[k]=tick;sections[k]=other.id;}
                }
            }
            for(int index:{1,0,2}) {
                const int id=sections[index];
                if(id>=0 && actors[id].active)
                    nearby.push_back({to_integer(actors[id].position),false,false,0x8000});
            }
        } else for(const auto& other:actors) {
            if (!other.active || other.id==player_id || other.steering.chosen!=target) continue;
            const auto& pilot=other.steering;
            // 8008418c reads the linked entry even after camera handover.
            // The body may already have moved since that pilot's callback.
            const bool registered=pilot.active &&
                (other.actor_class==1 || other.actor_class==3);
            nearby.push_back({registered?pilot.separation_position:to_integer(other.position),other.id==a.id,false,0});
        }
        const auto& orientation=controller.orientation;
        m.avoidance_force=steering::separation(*steering_tables_,m.family,controller.position,
            {orientation[6],orientation[7],orientation[8]},m.cruise,nearby);
        // In a tunnel the inset used by urban_region no longer contains
        // the aircraft. Keep the source dome up to its actual boundary.
        // MAING 8007dc90 aims at the corridor before the final pad.
        // 80075f6c checks the landing bit before entering the urban
        // gate search. A plain waypoint can be inside the tunnel itself.
        if(!world.space && world.retail && aircraft_move(a.order) && !fleeing &&
           objects[target].kind==-2 && (objects[target].flags&1) && world.dome_domains.size()>1) {
            region=dome_at(world,controller.position,region);
            const auto& gates=world.retail->gates;
            const int gate=dome_route(gates,region,world.urban_region(destination),int(world.dome_domains.size()));
            // 800760e8 also registers the pending landing corridor.
            if(urbanTests() && a.watched_gate!=gate) {
                a.watched_gate=gate;
                if(gate>=0)a.watch_order=++watch_sequence_;
            }
            if(gate>=0) {
                corridor=&gates[gate];
                destination=dome_corridor(*corridor);
            }
        }
        const bool landing=!fleeing && !corridor && objects[target].kind==-2 && (objects[target].flags&1);
        if(controller.parked)controller.landing_pad_active=false;
        else if(landing && (!controller.state || controller.state==7 || controller.state==8)) {
            if(!controller.landing_pad_active)reserveLandingPad(a,destination);
            destination=controller.landing_pad;
        }
        // A wave can continue its Move across the following camera cut.
        const bool continuing=shot_ && shot_->flight && shot_->flight->window(a.id);
        const bool timed=shot_ && !shot_->group_search() &&
            ((a.id==view_target && shot_->cast!=Cast::pass) || cast_companion(a.id) ||
             (shot_->cast!=Cast::appearance && (continuing || cast_arrival(controller.activation_clock))));
        // A pilot continuing across a cut still consumes its own movement
        // draws. Isolate them from the new group's asynchronous searches.
        unsigned pilot_random=0;
        const auto* step=shot_ && shot_->flight?
            shot_->flight->find(a.id,when-controller.activation_clock):nullptr;
        const bool scheduled=step && step->preceding!=PilotDraw::slow;
        if(scheduled)for(int i=0;i<step->preceding;++i)steering::next_random(pilot_random);
        auto& random=scheduled?pilot_random:timed?movement_random(when):steering_random_;
        const auto prior=random;
        steering::fly_toward(controller,*steering_tables_,destination,landing,
                             world.retail,region,random,world.space?&relative_motion:nullptr,corridor);
        // This passing fighter uses its own movement timing. Leave the
        // concurrent actors on their ordinary sequence, including the three
        // force draws each time the visible fighter moves.
        if(timed && shot_->cast==Cast::pass && random!=prior)
            for(std::size_t i=0;i<controller.motion.random_force.size();++i)
                steering::next_random(steering_random_);
        if(departing && corridor && !controller.state)controller.state=28;
        if(movie_mounts)fire_at(b);
        return_fire();
        // 800728d0: return fire without abandoning MoveTo. Either end
        // of the camera pair can be the gun. Acquiring a target alone
        // doesn't provoke a reply before the turret's first shot.
        if(!changed && cinematic && a.order==4 && m.family==1) {
            const int gun=a.id==view_target?viewpoint:(cast_combat()?view_target:-1);
            if(gun>=0 && actors[gun].active && actors[gun].actor_class==5) {
                const auto& mount=actors[gun].ground_turret[0];
                if(mount.fired_at_target && mount.target==a.id)fire_at(actors[gun]);
            }
        }
        if (formation) m.cruise=m.maximum;
    };
    if(falling) {
        turn(controller.next_callback);
        reset_crash_turn(a,world);
        return;
    }
    steering::run_clock(controller,now,turn,world.space?&orbital:nullptr,body_advance);
    // An Appear action from the pilot's own loss installs another
    // body here. Its spawn transform belongs to that new flight.
    if(!controller.active)return;
    if(!a.active && a.orders.acknowledged==AircraftOrders::crash)controller.next_callback=0;
    const auto& p=controller.position;const auto& v=controller.motion.velocity;
    a.position={double(p[0]),double(p[1]),double(p[2])};
    a.velocity={v[0]*velocityScale,v[1]*velocityScale,v[2]*velocityScale};
    a.yaw=controller.motion.yaw*tau/65536;
}

void Scenario::launch_round(Round shot,int when,bool turret) {
    shot.launch_clock=when;
    if(!shot.collision_class)shot.collision_class=flight_math::projectile_class(actors[shot.shooter].collision_class);
    if(world_ && player_id>=0) {
        const auto view=scriptedView();
        const auto eye=view?to_integer(view->eye):to_integer(actors[player_id].position);
        const auto origin=to_integer(shot.position);
        const auto& shooter=actors[shot.shooter];
        shot.wall_region=shooter.steering.road.active?shooter.steering.road.region:mission_region(*world_,origin);
        shot.world_contact=npc_world_contact(shot.weapon,origin,eye,shot.wall_region,
                                             cinematic?mission_region(*world_,eye):world_->region);
    }
    const auto& owner=actors[shot.shooter];
    const auto muzzle_velocity=shot.guide_period?owner.steering.motion.velocity:
        to_integer(flight_math::scale(owner.velocity,1/velocityScale));
    round_launches_.push_back({shot.position,shot.weapon,shot.collision_class,muzzle_velocity,turret,when});
    rounds_.push_back(std::move(shot));
}

bool Scenario::emit_gun_round(MissionActor& a,int target,const steering::GunRequest& request,
                              const steering::GunRound& muzzle,const FlightWorld& world,int when,
                              const steering::Matrix* turret_basis,bool inherit_velocity,int damage,unsigned cannon_flags,bool special_cannon) {
    const auto spec=npc_projectile_spec((request.descriptor>>2)&63,world.space,world.weapon_assets,cannon_flags);
    if(!spec.type)return false;
    Round shot{flight_math::world_vec(muzzle.origin),{},spec.lifetime/1040.,a.id};
    // MAING excludes ordinary pairs at 8002723c and explicitly registers
    // the intended victim at 80026c84. A miss can still strike the world.
    // The penetrating missile retains its multi-contact sweep.
    if(spec.weapon!=FlightWeapon::missile || spec.type!=10)shot.paired_target=target;
    // A straight type 5 missile has a half-life counter (80094ab4), but
    // the first expiry check (80095964) runs at the full profile deadline.
    if(spec.weapon==FlightWeapon::missile && spec.type==5) {
        const auto& profile=world.weapon_assets.missiles.at(spec.type);
        shot.remaining=(world.space?profile.space_life:profile.urban_life)/1040.;
    }
    shot.weapon=spec.weapon;shot.type=spec.type;shot.damage=damage<0?spec.damage:damage;
    shot.actor_half=spec.half;shot.actor_half_y=spec.half_y;shot.wall_half=spec.wall_half;
    shot.phase=spec.phase;shot.launch_pose=turret_basis?*turret_basis:steering::direction_basis(*steering_tables_,muzzle.direction);
    int speed=spec.speed;
    if(spec.weapon==FlightWeapon::missile && inherit_velocity) {
        //800947d8 inherits the magnitude of the muzzle transform velocity.
        speed=npc_missile_speed(*steering_tables_,to_integer(flight_math::scale(a.velocity,1/velocityScale)),speed);
    }
    steering::Vector velocity{};
    for(int i=0;i<3;++i)velocity[i]=int((std::int64_t(speed)*muzzle.direction[i])>>14);
    if(world.space)for(int i=0;i<3;++i)velocity[i]+=world.relative_motion[i];
    shot.velocity=flight_math::world_vec(velocity,velocityScale);
    launch_round(std::move(shot),when,turret_basis!=nullptr);
    round_launches_.back().special_cannon=special_cannon && spec.weapon==FlightWeapon::cannon;
    return true;
}

void Scenario::fire_bike(MissionActor& a,const MissionActor& b,const FlightWorld& world,int when,int region) {
    const auto position=position_at(a,when),target=position_at(b,when);
    const auto& road=a.steering.road;
    const auto frame=a.ground_motion_active?a.steering.orientation:
        steering::heading_matrix(*steering_tables_,road.active?road.yaw:std::lround(a.yaw*65536/tau));
    auto emit=[&](const steering::GunRequest& request) {
        SteeringTables::Mount mount; // MOB 5524 uses its own root as the gun transform.
        mount.orientation=steering::heading_matrix(*steering_tables_,0);
        if(a.steering.type==220) {
            const auto binding=steering_tables_->mounts.find({a.hierarchy,request.slot});
            if(binding==steering_tables_->mounts.end())return false;
            mount=binding->second;
        }
        const auto shot=steering::muzzle_round(*steering_tables_,mount,request,position,
            road.active?road.fraction:steering::Vector{},frame,target,steering_random_);
        return emit_gun_round(a,b.id,request,shot,world,when);
    };
    const bool infantry=a.model==3933 || a.model==3942;
    steering::road_fire(*steering_tables_,a.guns,position,frame,target,when,0,steering_random_,
        [&]{return world.retail->visible(region,target,position);},emit,
        infantry?&a.infantry:nullptr,&a.ground_motion.yaw,&a.ground_motion.speed);
}

RoadTraffic Scenario::road_traffic(int id,int when) {
    RoadTraffic traffic;traffic.self=id;traffic.signals=&street_signals_;
    if(world_ && world_->retail)for(auto it=world_->retail->gates.rbegin();it!=world_->retail->gates.rend();++it) {
        const auto& gate=*it;
        const int h=((gate.yaw+8192)>>14)&3,axis=(h&1)?0:2;
        auto center=gate.position;center[1]+=10240;center[axis]+=h>=2?-229376:229376;
        RoadTraffic::Point half{gate.width*32768,31480,gate.width*32768};half[axis]=65536;
        traffic.gates.push_back({center,half,h,gate.open,gate.destination});
    }
    auto add=[&](int other,const RoadDriver& p) {
        if(other==id || !p.active)return;
        auto pos=p.position,fraction=p.fraction;
        steering::advance_position(pos,fraction,p.velocity,when-p.previous_clock);
        traffic.peers.push_back({other,p.speed,p.following,pos,p.velocity,p.bucket_position,
            {steering_tables_->sine(p.yaw),0,steering_tables_->cosine(p.yaw)},p.bucket_clock});
    };
    for(auto it=actors.rbegin();it!=actors.rend();++it)if(it->active)add(it->id,it->steering.road);
    for(int i=int(civilians.slots.size())-1;i>=0;--i)add(AmbientTraffic::first_id+i,civilians.slots[i].road);
    std::stable_sort(traffic.peers.begin(),traffic.peers.end(),[](const RoadPeer& a,const RoadPeer& b) {
        return a.bucket_clock>b.bucket_clock;
    });
    return traffic;
}

void Scenario::steer_civilians(int region,int now,bool single) {
    auto& pop=civilians;
    if(pop.slots.empty() || !has_steering_view_)return;
    AmbientTraffic::View view{steering_view_.eye,steering_view_.nose};
    // 80070008 selects the incoming grid at the cut. 800c6cf0 still
    // reads the last published camera until the callback batch ends.
    if(view_mode)region=steering_tables_->roads.camera_region(view.eye);
    view.cone=civilian_spawn_cone_;
    if(civilian_range_.extended()) {
        view.suppress=civilian_range_.suppress;view.radius=civilian_range_.radius;view.order=&civilian_order_;
    }
    const int retain=civilian_range_.retain;
    auto in_sight=[&](const AmbientTraffic::Point& at) {
        AmbientTraffic::Point delta{at[0]-view.eye[0],at[1]-view.eye[1],at[2]-view.eye[2]};
        if(steering::length(*steering_tables_,delta)>=civilian_sight_)return false;
        const auto direction=steering::normalized(*steering_tables_,delta);
        int dot=0;for(int j=0;j<3;++j)dot+=direction[j]*view.nose[j];
        return (dot>>14)>=view.cone;
    };
    for(bool ran=false;!single || !ran;ran=true) {
        auto next=std::min_element(pop.slots.begin(),pop.slots.end(),[](const auto& a,const auto& b) {
            return a.wake!=b.wake?a.wake<b.wake:a.schedule_order<b.schedule_order;
        });
        if(next->wake>now)break;
        auto& s=*next;auto& d=s.road;
        const int when=s.wake,family=int(s.flying),id=AmbientTraffic::first_id+int(next-pop.slots.begin());
        // Model one PAL field from the script deadline. Two wakes drained
        // in the same native field can lie on opposite sides of publication.
        if(view_mode && traffic_cut_) {
            if(std::uint32_t(when)-traffic_cut_->issued<=pal_clock(1)) {
                view.eye=traffic_cut_->eye;
                view.nose=traffic_cut_->nose;
            } else {
                traffic_cut_.reset();
                view.eye=steering_view_.eye;
                view.nose=steering_view_.nose;
            }
        }
        const bool active=d.active;
        if(active)d.advance_clock(when);
        const bool distant=active && (std::abs(d.position[0]-view.eye[0])>retain ||
                                      std::abs(d.position[2]-view.eye[2])>retain);
        if(!active || distant) {
            AmbientTraffic::Point point{};
            bool placed=false;
            if(pop.population[family]<pop.limit(region,s.flying,active)) {
                auto peers=road_traffic(-1,when);
                std::vector<AmbientTraffic::Point> occupied;
                for(const auto& p:peers.peers)occupied.push_back(p.bucket_position);
                placed=pop.find(*steering_tables_,region,view,occupied,steering_random_,point);
            }
            if(active) {
                ++civilian_stats_.retired;
                if(in_sight(d.position))++civilian_stats_.retired_in_sight;
                street_signals_.release(d);
            }
            if(placed) {
                ++civilian_stats_.spawned;
                pop.place(s,steering_tables_->roads,region,point,when,steering_random_);
                if(in_sight(s.road.position))++civilian_stats_.spawned_in_sight;
                if(!active)++pop.population[family];
            } else {
                if(active)--pop.population[family];
                d={};s.wake=AmbientTraffic::reschedule(when+1000,steering_random_);
            }
            s.schedule_order=++turret_schedule_order_;
            continue;
        }
        d.region=region;
        if((d.position[0]>>14)!=(d.bucket_position[0]>>14) ||
           (d.position[2]>>14)!=(d.bucket_position[2]>>14))d.bucket_clock=when;
        d.bucket_position=d.position;
        auto peers=road_traffic(id,when);
        if(!d.plan(*steering_tables_,region,s.destination,-1,RoadOrder::move,&peers)) {
            street_signals_.release(d);d={};--pop.population[family];
            s.wake=AmbientTraffic::reschedule(when+4500,steering_random_);
        } else s.wake=d.next_clock=when+d.interval;
        s.schedule_order=++turret_schedule_order_;
    }
    for(auto& s:pop.slots)if(s.road.active)s.road.advance_clock(now);
}

void Scenario::damageCivilian(int id,int amount,bool player_origin,FlightWeapon weapon,int blast_damage,Vec3 blast_origin) {
    auto index=std::size_t(id-AmbientTraffic::first_id);
    if(index>=civilians.slots.size() || !amount)return;
    auto& s=civilians.slots[index];
    if(!s.road.active)return;
    if(amount==1 || amount==31)s.hull=-1;
    s.hull-=amount;
    if(s.hull>=0)return;
    if(player_origin)playerKill(1);
    // GP3DGR800c7750 dispatches presentation before recycling the road object.
    // Preserve its pose/model: a dormant slot no longer owns that information.
    const Vec3 position{double(s.road.position[0]),double(s.road.position[1]),double(s.road.position[2])};
    const bool visible=!world_ || !world_->effect_visible || world_->effect_visible(position,s.model,256);
    const bool wide=!visible && world_ && world_->wide_visible && world_->wide_visible(position,s.model,256);
    // The original amount31 ground branch has no effect without the special
    // collision source. Ordinary projectile deaths take one of the two paths.
    if(s.flying || amount!=31)civilian_destruction_.push_back({s,weapon,visible,wide,blast_damage,blast_origin});
    street_signals_.release(s.road);s.road={};
    --civilians.population[int(s.flying)];
    s.wake=AmbientTraffic::reschedule(int(std::lround(clock*1040))+4500,steering_random_);
    s.schedule_order=++turret_schedule_order_;
}

void Scenario::initialize_ground_turrets(MissionActor& a,int now) {
    const bool placed=a.actor_class==5;
    std::array<GroundTurretSpec,2> specs{};
    if(placed)specs[0]=placed_turret_spec(a.steering.type,a.hierarchy,a.shape_tree,steering_tables_);
    else if(!cinematic && (a.id==player_id || a.id==player_transfer))specs[0]=rhino_gun;
    else specs=ground_turrets(a.steering.type,a.steering.profile_flags);
    for(int index=0;index<2;++index) {
        const auto& spec=specs[index];if(placed?index!=0:!spec.row)continue;
        auto& state=a.ground_turret[index];
        if(state.initialized)continue;
        auto [period,inserted]=ground_turret_periods_.emplace(spec.row,spec.period());
        // 800ad5fc mutates the shared row, so two slow heavy constructors
        // successively change100->400->1000. Mining never uses the slow row.
        if(a.steering.departure==1 && (spec.row==4 || spec.row==5))
            period->second=period->second==100?400:period->second==400?1000:period->second;
        if(placed && a.steering.type>=32)
            period->second=period->second==100?400:period->second==200?500:period->second==400?1000:period->second==800?1400:period->second;
        if(placed && spec.row==2 && world_ && world_->space)period->second=200;
        if(placed && spec.row==15)a.presentation_model=placed_turret_base(steering::next_random(steering_random_));
        state={};state.initialized=true;state.pitch=spec.rotating() && spec.row!=15?-15000:0;
        // 800ae120 draws the placed gun's first delay in appearance order.
        // The mixed formations include turret draws between the vehicle
        // and pilot constructors on the same stream.
        const bool formation=shot_ && shot_->cast==Cast::arrivals &&
                             shot_->flight && shot_->flight->window_count;
        const bool timed=formation || (placed && cast_combat()) || (shot_ && shot_->cast==Cast::appearance);
        auto& random=timed?movement_random(now):steering_random_;
        state.last=now;state.next=now+period->second+275+steering::next_random(random)%570;
        state.schedule_order=++turret_schedule_order_;
    }
}

void Scenario::bind_ground_turret_targets(MissionActor& a) {
    for(auto& state:a.ground_turret)if(state.initialized) {
        if(a.order==2)state.target=live(a.target);
        else if(a.order==48)state.target=a.opportunistic_target;
        // 800b77b4 binds the first live aggressor after the explicit order,
        // then an escorted actor's first aggressor. 800c4f70 sets both children.
        // Attached children start with +ca=1, suppressing independent searches.
        auto bind_aggressor=[&](int roster) {
            const auto found=aggressors.find(roster);
            if(found!=aggressors.end())for(const auto& foe:found->second)
                if(foe.actor>=0 && std::size_t(foe.actor)<actors.size() && actors[foe.actor].active) {
                    state.target=foe.actor;break;
                }
        };
        if(a.order!=9) {
            bind_aggressor(a.id);
            if(a.order==3) {const int escort=live(a.target);if(escort>=0 && objects[escort].kind!=-2)bind_aggressor(escort);}
        }
    }
}
void Scenario::steer_all_ground_turrets(const FlightWorld& world,int now) {
    // A falling city fighter still owns its place in the pilot queue
    // (800722e4). Reset its hull on that turn and integrate the wreck
    // separately in steer_crash after the callback queue drains.
    auto falling=[&](const MissionActor& a) {
        const auto& c=a.steering;
        return a.lethal_stage==3 && a.active && !a.death_until && !world.space &&
            c.active && c.state==27 && c.crash.active && pilot_body(a) && aircraft_role(a,player_id)==15;
    };
    // Timed transports also keep their place. Their callbacks consume
    // the shared random stream and can launch rounds before they retire.
    auto rolling=[&](const MissionActor& a) {
        const auto& c=a.steering;
        return a.lethal_stage==3 && a.active && a.death_until && !world.space &&
            c.active && c.state==26 && c.crash.active && (pilot_orders(a) || movie_transport(a)) &&
            aircraft_role(a,player_id)==14;
    };
    //800262c4/8002bf04 drain by deadline, stable insertion order on equal
    //priority/time. Turrets, traffic and ordinary aircraft use priority zero;
    //80071cf8 registers the aircraft's callback through80026448.
    auto eligible=[&](const MissionActor& a) {
        if(!a.active || a.disabled || a.death_until)return false;
        if(a.id==player_id && !cinematic)return a.ground_turret[0].initialized;
        if(a.actor_class==5) {
            const auto spec=placed_turret_spec(a.steering.type,a.hierarchy,a.shape_tree,steering_tables_);
            return placed_turret_supported(spec.row) && spec.hierarchy;
        }
        return a.actor_class==4 && !world.space;
    };
    auto scheduled_binding=[](const MissionActor& a) {
        return a.actor_class==4 && a.ground_motion_active && a.ground_start_phase>0;
    };
    for(auto& a:actors)if(eligible(a)) {
        initialize_ground_turrets(a,now);
        // The driver owns the first lock. An off-road vehicle can have
        // an Attack order while still waiting for its initial coast.
        const bool waiting=cinematic && custom_required<0 && a.ground_motion_active &&
            !a.ground_spawn_road && a.ground_spawn_ready && a.ground_start_phase==0;
        if(a.actor_class==4 && !waiting && !scheduled_binding(a))bind_ground_turret_targets(a);
    }
    // A road-aligned vehicle keeps its lane controller while waiting for
    // orders. Register all peers before the first driver looks ahead.
    std::vector<MissionActor*> waiting;
    if(!world.space)for(auto& a:actors) {
        if(!a.active || a.actor_class!=4 || a.order || a.ground_mode ||
           a.model==3933 || a.model==3942 || a.ground_motion_active)continue;
        auto& c=a.steering;
        if(!c.road.active && (!a.ground_spawn_road || !begin_road(a,now)))continue;
        waiting.push_back(&a);
    }
    int epp_clock=int(pal_clock(fields_-1));
    for(;;) {
        MissionActor* next=nullptr;int deadline=now+1;std::uint64_t order=0;
        for(auto& a:actors)if(eligible(a))for(const auto& state:a.ground_turret)
            if(state.initialized && state.next<=now &&
               (state.next<deadline || (state.next==deadline && state.schedule_order<order))) {
                next=&a;deadline=state.next;order=state.schedule_order;
            }
        MissionActor* bind=nullptr;
        for(auto& a:actors)if(eligible(a) && scheduled_binding(a) &&
            a.ground_turret[0].initialized && a.steering.next_callback<=now &&
            a.ground_turret[0].binding_clock!=a.steering.next_callback && a.steering.next_callback<deadline) {
            bind=&a;deadline=a.steering.next_callback;
        }
        // Dormant traffic rescheduling shares the gameplay RNG and queue.
        // Movie3's first differing draw was an ambient wake before a turret
        // idle sweep in the same field; draining traffic afterward swapped it.
        const AmbientTraffic::Slot* ambient=nullptr;
        if(!world.space && has_steering_view_)for(const auto& slot:civilians.slots)
            if(slot.wake<=now && (slot.wake<deadline ||
                (slot.wake==deadline && slot.schedule_order<order))) {
                ambient=&slot;deadline=slot.wake;order=slot.schedule_order;
            }
        MissionActor* aircraft=nullptr;
        for(auto& a:actors)if((queued_aircraft(a,world) || falling(a) || rolling(a)) && a.steering.next_callback<=now &&
            (a.steering.next_callback<deadline ||
             (a.steering.next_callback==deadline && a.steering.schedule_order<order))) {
            aircraft=&a;deadline=a.steering.next_callback;order=a.steering.schedule_order;
        }
        // A Raptor can announce an attack before a later vehicle turn in
        // this field. Its callback interval is longer than a PAL field.
        MissionActor* raptor=nullptr;
        if(movie_ground_combat() && world.ground_height)
            for(auto& a:actors)if(a.active && a.actor_class==15 && a.model==2927 &&
               a.order!=32 && !a.death_until && a.lethal_stage!=3 && a.steering.next_callback<=now &&
               (a.steering.next_callback<deadline ||
                (a.steering.next_callback==deadline && a.steering.schedule_order<order))) {
                raptor=&a;deadline=a.steering.next_callback;order=a.steering.schedule_order;
            }
        // Airborne infantry and later drops share the same timed draws.
        // Run each driver's turn in deadline order, before a later drop.
        MissionActor* suit=nullptr;
        if(shot_ && shot_->body && shot_->cast==Cast::appearance)
            for(auto& a:actors)if(a.active && !a.destroyed && !a.death_until && a.actor_class==4 &&
               (a.model==3933 || a.model==3942) && a.ground_motion_active && a.ground_start_phase>0 &&
               shot_->infantry(a.ground_spawn_clock-shot_start_) && a.steering.next_callback<deadline) {
                suit=&a;deadline=a.steering.next_callback;
            }
        MissionActor* idle=nullptr;
        for(auto* a:waiting) {
            if(!a->active || a->order || a->ground_mode)continue;
            const auto& c=a->steering;
            if(c.road.next_clock<=now && (c.road.next_clock<deadline ||
               (c.road.next_clock==deadline && c.schedule_order<order))) {
                idle=a;deadline=c.road.next_clock;order=c.schedule_order;
            }
        }
        // Deliver a swept impact between the road callbacks on either side of it.
        // A traffic slot can retire or respawn at an earlier deadline in this field.
        AmbientTraffic::Slot* impact=nullptr;
        if(world.civilian_ship_collisions)for(auto& slot:civilians.slots)
            if(slot.road.active && slot.player_contact_due>=0 &&
               slot.player_contact_due<=now && slot.player_contact_due<=deadline) {
                impact=&slot;
                deadline=slot.player_contact_due;
            }
        // A timer posting an armed ground attack can precede a later
        // traffic wake even when the driver's next callback is still due.
        // Timed casts own their random draws, but a power-suit Move
        // list still runs before a city pilot at the same deadline.
        if(deadline<=now && cinematic && custom_required<0 && world.retail && !world.space && steering_tables_) {
            int timer=-1;
            for(int i=0;i<int(triggers.size());++i) {
                const auto& event=triggers[i];
                if(!event.armed || event.test!=1 || event.due>deadline ||
                   (timer>=0 && event.due>=triggers[timer].due))continue;
                // A positive TimeRelative was armed before a tied city
                // pilot turn. A power suit's Move list can introduce the
                // suit (800b7060) and remove an aircraft on that same tick.
                if(event.due==deadline) {
                    if(aircraft && !raptor && !idle && !impact && !suit && event.args[0]>0)
                        for(const auto& op:event.actions)if(op.code==4)
                            for(int id:members(op.args[0])) {
                                const auto& a=actors[id];
                                if(a.actor_class==4 && (a.model==3933 || a.model==3942))timer=i;
                            }
                    continue;
                }
                if(!movie_ground_combat())continue;
                for(const auto& op:event.actions)if(op.code==2)
                    for(int id:members(op.args[0])) {
                        const auto& a=actors[id];
                        if(a.active && a.actor_class==4 && a.ground_turret[0].initialized)timer=i;
                    }
            }
            if(timer>=0){fireTimer(timer);continue;}
        }
        // The scene queue processes earlier EPP contacts before the next
        // pilot samples its steering force. At a tie the pilot was queued
        // first. Leave the rest of the field to the normal round pass.
        if(deadline<=now && deadline-1>epp_clock && scriptedCamera()) {
            epp_clock=deadline-1;
            if(!rounds_.empty())advance_rounds(&world,deadline);
        }
        if(impact) {
            const int id=AmbientTraffic::first_id+int(impact-civilians.slots.data());
            impact->road.advance_clock(std::max(deadline,impact->road.previous_clock));
            impact->road.velocity=impact->player_contact_velocity;
            impact->player_contact_due=-1;
            if(impact->last_player_contact==deadline)damageCivilian(id,50,true);
            impact->last_player_contact=deadline;
            continue;
        }
        if(idle) {
            auto& c=idle->steering;
            auto& road=c.road;
            road.advance_clock(deadline);
            if((road.position[0]>>14)!=(road.bucket_position[0]>>14) ||
               (road.position[2]>>14)!=(road.bucket_position[2]>>14))road.bucket_clock=deadline;
            road.bucket_position=road.position;
            auto traffic=road_traffic(idle->id,deadline);
            traffic.idle_seed=&steering_random_;
            const int old_region=road.region;
            if(!road.plan(*steering_tables_,road.region,{},-1,RoadOrder::move,&traffic)) {
                if(road.action==RoadDriver::lost_lane) {
                    removeRoadVehicle(*idle);
                    continue;
                }
                road.speed=0;road.velocity={};road.interval=120;
            }
            if(road.region!=old_region)regionChanged(deadline); // 800c4e28
            road.next_clock+=road.interval;
            c.schedule_order=++turret_schedule_order_;
            continue;
        }
        if(suit) {
            const int target=live(suit->ground_mode?suit->ground_target:suit->target);
            steer_ground_motion(*suit,target<0?nullptr:&actors[target],world,
                                !suit->ground_mode && suit->order==0,deadline);
            continue;
        }
        if(raptor) {
            steer_raptor(*raptor,world,deadline);
            raptor->steering.schedule_order=++turret_schedule_order_;
            continue;
        }
        if(aircraft) {
            if(falling(*aircraft) && cinematic)reset_crash_turn(*aircraft,world);
            else {
                if(!aircraft->steering.active)prepare_aircraft(*aircraft,world);
                steer_aircraft(*aircraft,world,deadline,true);
            }
            if(aircraft->steering.active)aircraft->steering.schedule_order=++turret_schedule_order_;
            continue;
        }
        if(ambient) {steer_civilians(world.region,deadline,true);continue;}
        if(bind) {
            if(bind->steering.command==1 && deadline>=bind->lethal_clock) {
                bind->steering.command=-1;
                const auto previous=action_clock_;
                action_clock_=deadline;
                action({7,{bind->id}});
                action_clock_=previous;
                continue;
            }
            //800b77b4/800b90ec bind only at the parent's AI callback. In
            //Movie3 child6@16029 precedes its parent's bind@16032.
            bind_ground_turret_targets(*bind);
            bind->ground_turret[0].binding_clock=deadline;
            // The moving row-5 missile launcher reads both velocity and
            // yaw from the driver's turn, even within the same field.
            if(movie_ground_combat() && bind->ground_mode==22 &&
               ground_turrets(bind->steering.type,bind->steering.profile_flags)[0].row==5) {
                const int target=live(bind->ground_target);
                steer_ground_motion(*bind,target<0?nullptr:&actors[target],world,false,deadline);
            }
            continue;
        }
        if(!next)break;
        steer_ground_turrets(*next,world,deadline);
    }
}
void Scenario::steer_ground_turrets(MissionActor& a,const FlightWorld& world,int now) {
    if(a.disabled)return;
    if(a.actor_class==5 && a.steering.command==1 && now>=a.lethal_clock && world.retail && custom_required<0) {
        const auto previous=action_clock_;
        action_clock_=now;
        a.steering.command=-1;
        a.destroyed=true;
        a.active=false;
        removePlaced(a,true);
        if(!a.active && objects[a.id].team>=0)updateTeam(objects[a.id].team,a.id,false);
        action_clock_=previous;
        return;
    }
    if(a.id==player_id && !cinematic) {
        // The attached gun idles independently of the driver's weapon input.
        // Use the shared queue so its pitch and yaw draws precede later wakes.
        auto& state=a.ground_turret[0];
        state.update(rhino_gun,now-state.last,{},false,steering_random_);
        state.last=now;
        state.next=now+rhino_gun.period();
        state.schedule_order=++turret_schedule_order_;
        return;
    }
    initialize_ground_turrets(a,now);
    const bool placed=a.actor_class==5;
    auto specs=placed?std::array<GroundTurretSpec,2>{placed_turret_spec(a.steering.type,a.hierarchy,a.shape_tree,steering_tables_),{}}:
        ground_turrets(a.steering.type,a.steering.profile_flags,steering_tables_,a.hierarchy);
    for(int index=0;index<2;++index) {
        auto spec=specs[index];if(placed?(index!=0 || !placed_turret_supported(spec.row) || !spec.hierarchy):!spec.row)continue;
        auto& state=a.ground_turret[index];
        spec.interval=ground_turret_periods_.at(spec.row);
        while(state.next<=now) {
            const int when=state.next,elapsed=when-state.last;state.last=when;state.next+=spec.period();
            state.schedule_order=++turret_schedule_order_;
            if(placed && spec.row==19) {
                auto& control=a.steering;
                if(control.active)steering::advance_position(control.position,control.fraction,control.motion.velocity,when-control.last_clock);
                else {control.position=to_integer(a.position);control.fraction={};control.active=true;}
                control.last_clock=when;control.motion.velocity=world.relative_motion;
            }
            const auto& road=a.steering.road;
            const int heading=road.active?road.yaw:a.ground_motion_active?a.ground_motion.yaw:std::int16_t(std::lround(a.yaw*65536/tau));
            const auto parent=a.ground_motion_active?a.steering.orientation:steering::heading_matrix(*steering_tables_,heading);
            // Row 19 uses the steering controller for orbital drift. A live
            // controller also supplies the drawable and shutter bases. Keep
            // the parent heading as the PAL turret callback does.
            if(placed && spec.row==19)a.steering.orientation=parent;
            steering::Vector fraction{};
            const bool launcher=spec.row==5 && !placed && a.ground_motion_active && movie_ground_combat();
            const auto origin=position_at(a,when,launcher?&fraction:nullptr);
            const int pitch=spec.rotating()?std::int16_t(state.pitch+state.pitch_rate*elapsed):state.body_pitch;
            auto aim_spec=spec;if(placed)aim_spec.pivot[0]=spec.aim_pivot;
            const auto pivot=ground_turret_mount(*steering_tables_,aim_spec,origin,parent,
                std::int16_t(state.yaw+state.yaw_rate*elapsed),pitch,false,fraction).pivot;
            if(placed && state.target>=0 && (std::size_t(state.target)>=actors.size() || !actors[state.target].active))state.target=-1;
            bool newly_acquired=false;
            if(placed && state.target<0 && state.search_delay<=0) {
                std::vector<PlacedTurretTarget> targets;
                for(int id:target_registry_) {
                    const auto& other=actors[id];
                    if(other.active)
                        targets.push_back({other.id,target_classification(other.actor_class,other.target_known(),other.side),position_at(other,when)});
                }
                state.target=placed_turret_target(*steering_tables_,spec.row,a.steering.type,a.steering.placed_flags,
                    origin,heading,world.space,player_id,targets);
                newly_acquired=state.target>=0;
            }
            TurretAim aim;bool acquired=false;
            if(newly_acquired)acquired=true;
            else if(state.target>=AmbientTraffic::first_id) {
                const auto id=std::size_t(state.target-AmbientTraffic::first_id);
                if(id<civilians.slots.size() && civilians.slots[id].road.active) {
                    const auto& target=civilians.slots[id].road;auto p=target.position,f=target.fraction;
                    steering::advance_position(p,f,target.velocity,when-target.previous_clock);
                    aim=ground_turret_aim(*steering_tables_,spec,pivot,p,target.velocity,heading);acquired=true;
                }
            } else if(state.target>=0 && std::size_t(state.target)<actors.size() && actors[state.target].active) {
                const auto& target=actors[state.target];
                const auto velocity=target.steering.road.active?target.steering.road.velocity:
                    target.steering.active?target.steering.motion.velocity:to_integer(flight_math::scale(target.velocity,1/velocityScale));
                aim=placed && !spec.rotating()?placed_turret_fixed_aim(*steering_tables_,spec,origin,position_at(target,when),velocity,heading,world.space,steering_random_):
                    ground_turret_aim(*steering_tables_,spec,pivot,position_at(target,when),velocity,heading);acquired=true;
            }
            if(!acquired)state.target=-1; // 800ae408 unlinks a removed target before its idle branch.
            const int victim=state.target;
            bool report_attack=false;
            const int secondary=state.update(spec,elapsed,aim,acquired,steering_random_,newly_acquired,&report_attack);
            // 800ae9e0 requires a mission object at each end. Attached
            // weapons have no independent MOB and the driver reports.
            if(placed && report_attack && victim>=0 && std::size_t(victim)<actors.size()) {
                const auto previous=action_clock_;
                action_clock_=when;
                attacked(a.id,victim);
                action_clock_=previous;
            }
            if(state.release_target)state.target=-1;
            if(newly_acquired || state.target<0)state.fired_at_target=false;
            if(secondary<0)continue;
            // The paired body-mounted lasers launch from the pitch
            // used for this aim. The new body pitch is for the next turn.
            const bool body_laser=cinematic && custom_required<0 && !placed && (spec.flags()&0x800);
            auto muzzle=ground_turret_mount(*steering_tables_,spec,origin,parent,state.yaw,
                spec.rotating()?state.pitch:body_laser?pitch:state.body_pitch,secondary,fraction);
            const bool fixed=placed && !spec.rotating();
            if(fixed)muzzle.basis=steering::euler(*steering_tables_,0,aim.pitch,aim.yaw);
            const unsigned descriptor=fixed?(spec.row==2?6:66):(spec.flags()&0x400)?58:(spec.flags()&0x800)?unsigned((secondary?16:10)*4+2):6;
            steering::GunRound shot{muzzle.position,{muzzle.basis[6],muzzle.basis[7],muzzle.basis[8]}};
            // Mining row10 passes packet+37=1;8008ba80 selects50 damage.
            if(emit_gun_round(a,victim,{secondary,a.steering.departure,0,descriptor,false},shot,world,when,&muzzle.basis,
                              false,spec.row==10?50:-1,fixed && spec.row==2 && world.space?11:3,fixed && spec.row==2))
                state.fired_at_target=true;
        }
        if(placed && spec.row==19 && a.steering.active) {
            a.position=flight_math::world_vec(position_at(a,now));
            a.velocity=flight_math::world_vec(a.steering.motion.velocity,velocityScale);
        }
    }
}

void Scenario::steer_paired_turret(MissionActor& a,int now) {
    while(a.next_turret_clock<=now) {
        const int when=a.next_turret_clock,elapsed=when-a.last_turret_clock;
        a.last_turret_clock=when;a.next_turret_clock+=PairedLaserTurret::period;
        const int heading=std::int16_t(std::lround(a.yaw*65536/tau));
        const auto parent=steering::heading_matrix(*steering_tables_,heading);
        const auto origin=position_at(a,when);
        auto& state=a.paired_turret;
        if(a.opportunistic_target<0) {
            state.search(elapsed,steering_random_);
            continue;
        }
        const auto pivot=paired_turret_mount(*steering_tables_,origin,parent,
            std::int16_t(state.yaw+state.yaw_rate*elapsed),std::int16_t(state.pitch+state.pitch_rate*elapsed),false).pivot;
        TurretAim aim;
        const int id=a.opportunistic_target;
        if(id>=AmbientTraffic::first_id) {
            const auto slot=std::size_t(id-AmbientTraffic::first_id);
            if(slot<civilians.slots.size() && civilians.slots[slot].road.active) {
                const auto& road=civilians.slots[slot].road;
                auto p=road.position,f=road.fraction;
                steering::advance_position(p,f,road.velocity,when-road.previous_clock);
                aim=paired_turret_aim(*steering_tables_,pivot,p,road.velocity,heading);
            }
        } else if(id>=0 && std::size_t(id)<actors.size() && actors[id].active) {
            const auto& target=actors[id];
            const auto velocity=target.steering.road.active?target.steering.road.velocity:
                target.steering.active?target.steering.motion.velocity:
                to_integer(flight_math::scale(target.velocity,1/velocityScale));
            aim=paired_turret_aim(*steering_tables_,pivot,position_at(target,when),velocity,heading);
        }
        const int subtype=state.update(elapsed,aim.yaw,aim.pitch,aim.range);
        if(state.release_target)a.opportunistic_target=-1;
        if(!subtype)continue;
        const auto muzzle=paired_turret_mount(*steering_tables_,origin,parent,state.yaw,state.pitch,subtype==16);
        Vec3 velocity;
        velocity.x=((std::int64_t(muzzle.basis[6])*70000)>>14)*velocityScale;
        velocity.y=((std::int64_t(muzzle.basis[7])*70000)>>14)*velocityScale;
        velocity.z=((std::int64_t(muzzle.basis[8])*70000)>>14)*velocityScale;
        Round shot{{double(muzzle.position[0]),double(muzzle.position[1]),double(muzzle.position[2])},velocity,700./1040,a.id};
        shot.damage=200;shot.type=subtype;shot.actor_half=250;shot.actor_half_y=200;shot.wall_half=100;shot.weapon=FlightWeapon::laser;
        shot.launch_pose=muzzle.basis;
        shot.paired_target=id;
        launch_round(std::move(shot),when,true);
    }
}

void Scenario::steer_raptor(MissionActor& a,const FlightWorld& world,int now) {
    using namespace flight_math;
    auto& c=a.steering;auto& m=a.npc_raptor;auto& nav=a.npc_raptor_navigation;
    const auto& t=*steering_tables_;
    const bool filmed=movie_ground_combat();
    if(!m.started) {
        m.npc=m.started=true;m.heading=std::int16_t(std::lround(a.yaw*65536/tau));
        m.velocity=to_integer(scale(a.velocity,1/velocityScale));m.clock=c.activation_clock;m.previous_side_mode=0;
        m.rendered_pose={m.standing_positions(t),m.standing_rotations(t)};
        for(std::size_t i=0;i<world.dome_domains.size();++i) {
            const auto& d=world.dome_domains[i];
            if(a.position.x>=d.min.x+131072 && a.position.x<=d.max.x-131072 &&
               a.position.z>=d.min.z+131072 && a.position.z<=d.max.z-131072){nav.collision_region=int(i);break;}
        }
        a.guns={};a.guns.profile=c.profile_flags;a.guns.mounts=c.weapons;a.guns.skill=c.departure;
        c.position=to_integer(a.position);c.fraction={};c.last_clock=c.activation_clock;
        // Appear has a heading, but writes the body matrix only after
        // the first turn. The first gun uses the constructor transform.
        c.motion.velocity=m.velocity;c.orientation=filmed?steering::heading_matrix(t,0):m.body(t);c.active=true;
        m.npc_body_identity=m.head_identity=true;
    }
    while(c.next_callback<=now) {
        const int when=c.next_callback;
        steering::advance_position(c.position,c.fraction,m.velocity,when-c.last_clock);c.last_clock=when;
        int region=0;
        for(std::size_t i=0;i<world.dome_domains.size();++i) {
            const auto& d=world.dome_domains[i];
            if(c.position[0]>=d.min.x+131072 && c.position[0]<=d.max.x-131072 &&
               c.position[2]>=d.min.z+131072 && c.position[2]<=d.max.z-131072) {region=int(i);break;}
        }
        const auto previous_body=c.orientation;
        unsigned spent=0;
        const auto fire_at=[&](int foe_id) {
            if(foe_id<0 || std::size_t(foe_id)>=actors.size() || !actors[foe_id].active || objects[foe_id].kind==-2)return;
                auto foe=position_at(actors[foe_id],when),attack_delta=foe;
                for(int i=0;i<3;++i)attack_delta[i]-=c.position[i];
                const int previous_aim=m.aim;
                const auto head=m.rendered_pose.positions.at(0x100d7);
                spent|=raptor_fire(t,m,a.guns,attack_delta,when,spent,steering_random_,
                    [&]{return world.retail->visible(nav.collision_region,foe,c.position);},[&](const steering::GunRequest& request) {
                        const int type=(request.descriptor>>2)&63;
                        if(type<1 || type>9)return false;
                        steering::Matrix barrel;
                        const auto origin=raptor_muzzle(t,c.position,c.fraction,previous_body,head,
                            previous_aim,request.slot,filmed && m.npc_body_identity,filmed && m.head_identity,&barrel);
                        steering::Vector direction{};
                        if(filmed)direction={barrel[6],barrel[7],barrel[8]};
                        else {
                            for(int i=0;i<3;++i)direction[i]=foe[i]-origin[i];
                            direction=steering::normalized(t,direction);
                        }
                        if((request.descriptor&3)!=1 && request.skill>=1 && request.skill<=3) {
                            constexpr int spread[]={0,150,70,35};
                            for(auto& d:direction)d+=steering::next_random(steering_random_)%spread[request.skill]-2*spread[request.skill];
                        }
                        direction=steering::normalized(t,direction);
                        steering::Vector velocity{};for(int i=0;i<3;++i)velocity[i]=(direction[i]*40000)>>14;
                        Round shot{world_vec(origin),world_vec(velocity,velocityScale),1/1.04,a.id};shot.type=type;
                        shot.launch_pose=steering::direction_basis(t,direction);
                        if(filmed)shot.paired_target=foe_id;
                        launch_round(std::move(shot),when);return true;
                    });
        };
        const int previous_target=c.chosen;
        int target=live(a.target);
        if(a.target>=0 && objects[a.target].kind==-1) {
            if(c.generation!=a.order_generation || c.reference!=a.target || c.chosen<0 ||
               (objects[c.chosen].kind!=-2 && (!actors[c.chosen].active || actors[c.chosen].destroyed))) {
                std::vector<steering::GroupTarget> group;
                for(int id:members(a.target))group.push_back({id,objects[id].kind==-2,actors[id].active,actors[id].destroyed});
                c.chosen=steering::group_target(group,steering_random_);
            }
            target=c.chosen;
        } else c.chosen=target;
        if(filmed && (c.generation!=a.order_generation || c.reference!=a.target ||
           previous_target!=target))objects[a.id].flags&=~8;
        c.generation=a.order_generation;c.reference=a.target;
        if(target>=0 && target!=a.id && (a.order==2 || a.order==3 || a.order==4 || a.order==8)) {
            auto destination=position_at(actors[target],when);
            int target_region=region;
            for(std::size_t i=0;i<world.dome_domains.size();++i) {
                const auto& d=world.dome_domains[i];
                if(destination[0]>=d.min.x+131072 && destination[0]<=d.max.x-131072 &&
                   destination[2]>=d.min.z+131072 && destination[2]<=d.max.z-131072) {target_region=int(i);break;}
            }
            int limit=-1;
            if(target_region!=region) {
                const int gate=dome_route(world.retail->gates,region,target_region,int(world.dome_domains.size()));
                if(gate>=0)destination=dome_corridor(world.retail->gates[gate]);
                else destination=c.position;
            } else if(objects[target].kind!=-2) {
                auto velocity=to_integer(scale(actors[target].velocity,1/velocityScale));velocity[1]=0;
                limit=steering::length(t,velocity);
            }
            auto delta=destination;for(int i=0;i<3;++i)delta[i]-=c.position[i];
            if(a.order==3 && objects[target].kind!=-2 && target_region==region) {
                const int range=std::max(std::abs(delta[0]),std::abs(delta[2]))+
                    std::min(std::abs(delta[0]),std::abs(delta[2]))/2;
                limit=range<=32768?range*3994/32768:3994;
                if(range<16384)limit=range*3994/16384-3994;
            }
            if(a.order==4 || a.order==8)limit=-1;
            if(a.order==3 && objects[target].kind==-2)limit=3994;
            if(a.order==3 && target_region!=region)limit=4994;
            int peer_angle=0,nearest=0;
            for(const auto& peer:actors) {
                if(!peer.active || peer.id==a.id || (peer.model!=2927 && peer.model!=953))continue;
                const auto p=position_at(peer,when);
                if(std::abs(p[1]-c.position[1])>8192)break;
                const steering::Vector offset{c.position[0]-p[0],0,c.position[2]-p[2]};
                const int range=steering::distance(offset);
                if(range<8192 && (!nearest || range<nearest)) {
                    nearest=range;peer_angle=t.polar(p[2]-c.position[2],p[0]-c.position[0]).angle;
                }
            }
            if(nearest)peer_angle=-std::int16_t(peer_angle-m.heading)/3;
            if(a.order==2) {
                if(filmed && limit>=0 && objects[target].kind!=-2)
                    approach_attack(a,actors[target],when,c.position,destination);
                fire_at(target);
            }
            auto preview=m;auto preview_nav=nav;
            preview_nav.order(preview,t,delta,limit,when,peer_angle,0);
            auto avoidance=steering::raptor_paths(t,c.position,m.velocity,m.speed,previous_body);
            avoidance.heading=preview.heading;avoidance.jump_type=nav.jump_type;
            const bool query=m.speed>10 && preview.mode!=1 && preview.mode!=10;
            if(query) {
                std::optional<steering::GroundGate> current_gate;
                for(auto it=world.retail->gates.rbegin();it!=world.retail->gates.rend();++it) {
                    if(it->source!=region)continue;
                    const int heading=((it->yaw+8192)>>14)&3,axis=(heading&1)?0:2;
                    steering::GroundGate gate{it->position,{it->width*32768,31480,it->width*32768}};
                    gate.center[1]+=10240;gate.center[axis]+=heading>=2?-229376:229376;gate.half[axis]=65536;
                    if(std::abs(gate.center[0]-c.position[0])<=gate.half[0] &&
                       std::abs(gate.center[1]-c.position[1]-1000)<=gate.half[1] &&
                       std::abs(gate.center[2]-c.position[2])<=gate.half[2]) {current_gate=gate;break;}
                }
                steering::raptor_costs(avoidance,world.retail->candidates(region,avoidance.lo,avoidance.hi),
                                      current_gate,t.polar(delta[2],delta[0]).angle);
                nav.jump_type=avoidance.jump_type;
            }
            nav.order(m,t,delta,limit,when,peer_angle,avoidance.mask);
            if(std::abs(delta[0])>=20000 || std::abs(delta[2])>=20000) {
                // GAMERAPT 8011cf64 visits registered pilot gates before
                // moving the NPC's own collision region.
                if(urbanTests())scriptGates(when);
                nav.collision_region=raptor_gate_region(world.retail->gates,nav.collision_region,c.position,previous_body);
            }
            if(query)m.heading=avoidance.heading;
            if(a.order==2 && std::abs(delta[0])<16000 && std::abs(delta[2])<16000)m.mode=9;
        } else m.mode=9;
        if(a.order!=9) {
            const auto roster=aggressors.find(a.id);
            if(roster!=aggressors.end())for(const auto& foe:roster->second)fire_at(foe.actor);
            if(a.order==3 && target>=0 && objects[target].kind!=-2) {
                const auto escorted=aggressors.find(target);
                if(escorted!=aggressors.end())for(const auto& foe:escorted->second)fire_at(foe.actor);
            }
        }
        steering::Vector center{};for(int i=0;i<3;++i)center[i]=std::int32_t(std::uint32_t(c.position[i])*256);
        const auto ground=world.retail->sweep(nav.collision_region,center,{0,-256,0},0x400000,{8192,8192,8192},true);
        const int clearance=ground.tick<=0x400000?ground.tick+32:-1;
        nav.advance(m,t,when,clearance,int(std::min(double(INT32_MAX),world.ceiling)),c.position[1],previous_body);
        c.orientation=m.body(t);nav.animation_flags(m);
        if(filmed)raptor_mount_update(m,t,c.orientation);
        if(m.mode!=2 && m.mode!=10)for(int side=0;side<2;++side) {
            const unsigned name=side?0x100e9:0x100e4;
            const auto foot=m.rendered_pose.positions.at(name);auto start=center;
            for(int axis=0;axis<3;++axis)for(int r=0;r<3;++r)
                start[axis]+=int((std::int64_t(foot[r])*256*c.orientation[r*3+axis])>>14);
            start[1]+=4000*256;
            const auto hit=world.retail->sweep(nav.collision_region,start,{0,-256,0},0x400000,{8192,8192,8192},true);
            m.foot_raise[side]=0;
            if(hit.tick<=0x400000) {
                m.foot_raise[side]=std::int16_t(std::max(0,3968-hit.tick));m.foot_normals[side]=hit.normal;
                const auto rotation=raptor_foot_rotation(t,m.heading,hit.normal);
                m.rendered_pose.rotations[name]=m.rendered_pose.rotations[name+1]=rotation;
            }
        }
        m.advance_model_gait(t);c.motion.velocity=m.velocity;c.motion.yaw=m.heading;c.next_callback=when+32;
    }
    auto position=c.position,fraction=c.fraction;
    steering::advance_position(position,fraction,m.velocity,now-c.last_clock);
    a.position=world_vec(position);a.velocity=world_vec(m.velocity,velocityScale);a.yaw=m.heading*tau/65536;
}

void Scenario::start_ground(MissionActor& a,int when) {
    a.ground_spawn_clock=when;
    if(!steering_tables_ || !world_ || steering_tables_->roads.regions.empty())return;
    auto cell=to_integer(a.spawn);cell[0]=(cell[0]&~4095)+2048;cell[2]=(cell[2]&~4095)+2048;
    // GP3DGR 800c3bf4 selects the padded road grid from the unsnapped
    // placement. Only then does 800b6c70 centre it for lane matching.
    const auto& map=steering_tables_->roads;
    const auto surface=map.surface(map.camera_region(to_integer(a.spawn)),cell);
    const int heading=((std::int16_t(a.spawn_yaw)+0x12000)/16384)&3;
    a.ground_spawn_road=false;
    for(int lane=0;lane<3;++lane)
        a.ground_spawn_road|=(steering_tables_->roads.lane(surface,cell,lane)&63)==heading*16+1;
    // 800b64c0 places falling vehicles from this surface at creation.
    // A cinematic can draw the body before the first motion callback.
    // Infantry retain authored height, including deployment in midair.
    if(cinematic && custom_required<0 && !world_->space &&
       !a.ground_spawn_road && a.model!=3933 && a.model!=3942) {
        const auto clearance=steering_tables_->road_clearance.find(a.model);
        if(clearance!=steering_tables_->road_clearance.end())
            a.position.y=surface.height+clearance->second+1000;
    }
    // Order simultaneous lane callbacks by appearance, including groups.
    if(a.ground_spawn_road)a.steering.schedule_order=++turret_schedule_order_;
    a.ground_wake_delay=a.ground_spawn_road?0:steering::next_random(cast_arrival(when)?movement_random(when):steering_random_)%1000;
    a.ground_spawn_ready=true;a.ground_start_phase=0;a.ground_body_field=next_ground_body_field(when);
    a.ground_body_clock=int(pal_clock(a.ground_body_field));
}

bool Scenario::steer_ground_motion(MissionActor& a,const MissionActor* target,const FlightWorld& world,bool idle,int until) {
    auto& c=a.steering;auto& m=a.ground_motion;
    const bool infantry=a.model==3933 || a.model==3942;
    const auto* frames=infantry && shot_?shot_->infantry(a.ground_spawn_clock-shot_start_):nullptr;
    auto align_body=[&](int when) {
        if(!frames)return;
        const int first=shot_start_+frames->appearance;
        const auto end=frames->offsets+frames->count;
        const auto next=std::upper_bound(frames->offsets,end,when-first);
        if(next!=end)a.ground_body_clock=first+*next;
    };
    auto landing_distances=[&](steering::Vector position,int region) {
        steering::Vector distances;
        constexpr int x[]{0,-400,400},z[]{0,200,200};
        for(int i=0;i<3;++i) {
            auto start=position;start[0]+=x[i];start[1]+=2000;start[2]+=z[i];
            for(auto& v:start)v=std::int32_t(std::uint32_t(v)*256);
            const auto hit=world.retail->sweep(region,start,{0,-256,0},0x400000,{8192,8192,8192},true);
            distances[i]=hit.tick==CollisionHit::miss?0x400000:hit.tick-2000;
        }
        return distances;
    };
    const auto clearance=steering_tables_->road_clearance.find(a.model);
    if(clearance==steering_tables_->road_clearance.end())return false;
    const int now=until>=0?until:int(std::lround(clock*1040));
    a.ground_applied_generation=a.ground_generation;
    if(!a.ground_motion_active) {
        a.ground_motion_active=true;
        const bool driving=c.road.active;
        const bool fresh=!c.active && !driving;
        m={};m.maximum=m.cruise=int(speeds[a.id]);
        m.speed=driving?c.road.speed:c.active?c.motion.requested:m.maximum;
        m.velocity=to_integer(flight_math::scale(a.velocity,1/velocityScale));
        m.yaw=std::int16_t(std::lround(a.yaw*65536/tau));
        m.clearance=clearance->second+50;m.grounded=true;
        m.orientation=steering::heading_matrix(*steering_tables_,m.yaw);
        street_signals_.release(c.road);c.road={};
        c.position=to_integer(a.position);c.fraction={};
        if(!c.active && !driving && !steering_tables_->roads.regions.empty()) {
            int region=0;
            for(std::size_t i=0;i<world.dome_domains.size();++i) {
                const auto& d=world.dome_domains[i];
                if(c.position[0]>=d.min.x+131072 && c.position[0]<=d.max.x-131072 &&
                   c.position[2]>=d.min.z+131072 && c.position[2]<=d.max.z-131072) {region=int(i);break;}
            }
            auto cell=c.position;cell[0]=(cell[0]&~4095)+2048;cell[2]=(cell[2]&~4095)+2048;
            const auto surface=steering_tables_->roads.surface(region,cell);
            // A timed offset placement restores its authored yaw after
            // Appear. The live vehicle keeps the constructor's heading.
            const auto arrival=cinematic && custom_required<0 && a.ground_spawn_ready && !world.space
                ? c.spawn_yaw : a.spawn_yaw;
            const int heading=((std::int16_t(arrival)+0x12000)/16384)&3;
            bool on_road=false;
            for(int lane=0;lane<3;++lane)
                on_road|=(steering_tables_->roads.lane(surface,cell,lane)&63)==heading*16+1;
            if(on_road) {
                c.position=cell;m.yaw=std::int16_t(heading*16384);
                const int velocity=m.maximum>0?0x100000/(0x100000/m.maximum):1;
                m.velocity={steering_tables_->sine(m.yaw)*velocity>>14,0,steering_tables_->cosine(m.yaw)*velocity>>14};
                m.orientation=steering::heading_matrix(*steering_tables_,m.yaw);
            }
            // 800b64c0 shares lane placement, but restores authored infantry Y.
            if(!infantry)c.position[1]=surface.height+clearance->second+(on_road?0:1000);
        }
        c.active=true;c.orientation=m.orientation;c.last_clock=c.next_callback=now;
        if(fresh) {
            if(!a.ground_spawn_ready)start_ground(a,a.ground_spawn_clock);
            if(a.ground_spawn_ready) {
                c.last_clock=a.ground_spawn_clock;
                align_body(c.last_clock);
                const int period=m.maximum>0?0x100000/m.maximum:0x100000;
                c.next_callback=c.last_clock+(a.ground_spawn_road?period:a.ground_wake_delay);
                if(!a.ground_spawn_road && c.next_callback<a.ground_command_clock)
                    c.next_callback+=((a.ground_command_clock-c.next_callback+999)/1000)*1000;
                a.ground_start_phase=a.ground_spawn_road?1:0;
                m.yaw=std::int16_t(a.spawn_yaw);
                a.ground_body={};a.ground_body.yaw=m.yaw;
            } else a.ground_start_phase=2;
        } else {
            a.ground_start_phase=2;
            a.ground_body_field=next_ground_body_field(now);a.ground_body_clock=int(pal_clock(a.ground_body_field));
            a.ground_body={};a.ground_body.yaw=m.yaw;
        }
        if(infantry) {
            m.cruise=512;
            const auto landing=landing_distances(c.position,world.region);
            if(*std::min_element(landing.begin(),landing.end())>3000) {
                a.infantry.jumping=true;m.velocity={0,-128,0};a.infantry.phase=4;
            }
            a.guns={};a.guns.profile=c.profile_flags;a.guns.mounts=c.weapons;a.guns.skill=c.departure;
            c.motion.velocity=m.velocity;
        }
    }
    // Attachment gravity runs once per game frame. Where the original
    // script has measured intervals, use them for this appearance only.
    // The usual 25 Hz accumulator and the host redraw rate stay independent.
    const bool body_schedule=a.ground_spawn_ready;
    auto body_clock=[&] {return a.ground_body_clock;};
    while(c.next_callback<=now || (body_schedule && body_clock()<=now)) {
        const bool body=body_schedule && body_clock()<c.next_callback;
        const int when=body?body_clock():c.next_callback;
        steering::advance_position(c.position,c.fraction,m.velocity,when-c.last_clock);c.last_clock=when;
        if(!body && a.ground_start_phase==0 && !idle) {
            m.speed=0;a.ground_start_phase=1;
            c.next_callback=when+(m.maximum>0?0x100000/m.maximum:0x100000);
            continue;
        }
        if(!body && idle) {
            // A road-aligned spawn coasts to the next lane centre before
            // waiting for orders. Off-road spawns keep settling vertically.
            if(a.ground_spawn_road && a.ground_start_phase==1) {
                m.speed=0;m.velocity={};c.motion.velocity={};
                a.ground_start_phase=2;
            }
            c.next_callback=when+1000;
            continue;
        }
        if(!body && a.ground_start_phase==1) {
            if(!infantry)m.speed=m.maximum;
            a.ground_start_phase=2;
        }
        int region=0;
        for(std::size_t i=0;i<world.dome_domains.size();++i) {
            const auto& d=world.dome_domains[i];
            if(c.position[0]>=d.min.x+131072 && c.position[0]<=d.max.x-131072 &&
               c.position[2]>=d.min.z+131072 && c.position[2]<=d.max.z-131072) {region=int(i);break;}
        }
        steering::Vector raw{};for(int i=0;i<3;++i)raw[i]=std::int32_t(std::uint32_t(c.position[i])*256);
        const auto ground=world.retail->sweep(region,raw,{0,-256,0},0x400000,{8192,8192,8192},true);
        if(body) {
            a.ground_body_clock+=int(pal_clock(a.ground_body_field+2)-pal_clock(a.ground_body_field));
            align_body(when);
            a.ground_body_field+=2;
            if(!a.ground_spawn_road || a.ground_start_phase==2) {
                const bool grounded=m.grounded;
                a.ground_body.update(*steering_tables_,m.clearance,
                    ground.tick==CollisionHit::miss?-1:ground.tick,ground.normal,m.velocity,m.grounded);
                if(infantry && a.infantry.jump_velocity)m.grounded=grounded;
                c.orientation=a.ground_body.orientation;c.motion.velocity=m.velocity;
            }
            continue;
        }
        // 800b91a4 resolves the combat order separately from the OffRoad
        // movement target. The initial coast and body ticks skip this call.
        if(!a.disabled && a.order==2) {
            const int foe=live(a.target);
            if(foe>=0 && foe!=a.id && objects[foe].kind>=0)
                approach_attack(a,actors[foe],when,c.position,position_at(actors[foe],when));
        }
        auto avoidance=steering::ground_paths(*steering_tables_,c.position,m.velocity,m.peak_speed,m.orientation);
        if(steering::distance(m.velocity)) {
            std::optional<steering::GroundGate> current_gate;
            for(auto it=world.retail->gates.rbegin();it!=world.retail->gates.rend();++it) {
                if(it->source!=region)continue;
                const int heading=((it->yaw+8192)>>14)&3,axis=(heading&1)?0:2;
                steering::GroundGate gate{it->position,{it->width*32768,31480,it->width*32768}};
                gate.center[1]+=10240;gate.center[axis]+=heading>=2?-229376:229376;gate.half[axis]=65536;
                if(std::abs(gate.center[0]-c.position[0])<=gate.half[0] &&
                   std::abs(gate.center[1]-c.position[1]-1000)<=gate.half[1] &&
                   std::abs(gate.center[2]-c.position[2])<=gate.half[2]) {current_gate=gate;break;}
            }
            steering::ground_costs(avoidance,world.retail->candidates(region,avoidance.lo,avoidance.hi),current_gate);
        }
        auto delta=target?movement_destination(a,*target,when):c.position;
        for(int i=0;i<3;++i)delta[i]-=c.position[i];
        int stop_range=8000;
        if(c.initial.mass==2)stop_range=target && target->steering.initial.mass==3?7000:10500;
        else if(c.type==239 || c.type==225)stop_range=48000;
        steering::Vector landing{};
        if(infantry) {
            const int combat=a.order==2?live(a.target):-1;
            const auto threats=aggressors.find(a.id);
            a.infantry.has_enemy=threats!=aggressors.end() && !threats->second.empty();
            a.infantry.blocked=a.disabled;
            if(combat>=0)fire_bike(a,actors[combat],world,when,region);
            landing=landing_distances(c.position,region);
        }
        m.update(*steering_tables_,delta,target!=nullptr,false,stop_range,
                 ground.tick==CollisionHit::miss?-1:ground.tick,ground.normal,avoidance.mask,int(avoidance.weight),
                 infantry?&a.infantry:nullptr,cast_arrival(a.ground_spawn_clock) &&
                 (shot_->cast!=Cast::appearance || frames)?&movement_random(when):&steering_random_,landing);
        if(infantry) {
            a.infantry.animate(m.velocity[2],when);
            // The parent callback visits its threat links after movement/gait.
            auto fire_threats=[&](int roster) {
                const auto found=aggressors.find(roster);
                if(found!=aggressors.end())for(const auto& foe:found->second)
                    if(foe.actor>=0 && std::size_t(foe.actor)<actors.size() && actors[foe.actor].active)
                        fire_bike(a,actors[foe.actor],world,when,region);
            };
            if(a.order!=9) {
                fire_threats(a.id);
                if(a.order==3) {const int escort=live(a.target);if(escort>=0 && objects[escort].kind!=-2)fire_threats(escort);}
            }
        }
        c.motion.velocity=m.velocity;c.motion.requested=m.speed;c.motion.cruise=m.cruise;
        c.motion.yaw=m.yaw;c.orientation=m.orientation;c.next_callback=when+60;
        a.ground_body.yaw=m.yaw;a.ground_body.roll=m.roll;a.ground_body.pitch=m.pitch;
    }
    // Publish the field pose once, after the shared queue drains.
    if(until>=0)return true;
    auto position=c.position,fraction=c.fraction;
    steering::advance_position(position,fraction,m.velocity,now-c.last_clock);
    a.position=flight_math::world_vec(position);a.velocity=flight_math::world_vec(m.velocity,velocityScale);a.yaw=m.yaw*tau/65536;
    return true;
}

bool Scenario::steer_ground_return(MissionActor& a,const MissionActor& b,const FlightWorld& world) {
    auto& c=a.steering;
    const auto clearance=steering_tables_->road_clearance.find(a.model);
    if(clearance==steering_tables_->road_clearance.end() || steering_tables_->roads.regions.empty())return false;
    const int now=int(std::lround(clock*1040));
    int region=0;
    for(std::size_t i=0;i<world.dome_domains.size();++i) {
        const auto& d=world.dome_domains[i];
        if(a.position.x>=d.min.x+131072 && a.position.x<=d.max.x-131072 &&
           a.position.z>=d.min.z+131072 && a.position.z<=d.max.z-131072) {region=int(i);break;}
    }
    const bool fresh=a.ground_spawn_ready && !a.ground_motion_active && !c.active && !c.road.active &&
        a.ground_spawn_clock==a.ground_command_clock &&
        (fields_<2 || a.ground_spawn_clock>=int(pal_clock(fields_-2)));
    a.ground_motion_active=false;
    if(a.ground_applied_generation!=a.ground_generation) {
        a.ground_applied_generation=a.ground_generation;
        street_signals_.release(c.road);c.road={};
        c.position=to_integer(a.position);c.fraction={};c.active=true;
        c.motion.velocity=to_integer(flight_math::scale(a.velocity,1/velocityScale));
        c.motion.cruise=int(speeds[a.id]);c.motion.requested=steering::length(*steering_tables_,c.motion.velocity);
        c.motion.yaw=std::int16_t(std::lround(a.yaw*65536/tau));
        c.last_clock=c.next_callback=now;
        a.ground_start_phase=2;
        // 800b64c0 constructs the vehicle before 800ba534 accepts OnRoad.
        // Keep the first lane traverse or the falling wake and one period.
        // Later orders retain their current pose and never replay the spawn.
        if(fresh && c.motion.cruise>0 && c.motion.cruise<=0x100000) {
            RoadDriver first;
            if(a.ground_spawn_road && first.begin(steering_tables_->roads,region,to_integer(a.spawn),
                    a.spawn_yaw,c.motion.cruise,clearance->second,a.ground_spawn_clock)) {
                c.position=first.position;c.motion.velocity=first.velocity;
                c.motion.requested=first.speed;c.motion.yaw=first.yaw;
                c.last_clock=first.previous_clock;c.next_callback=first.next_clock;
            } else if(!a.ground_spawn_road && world.retail) {
                auto cell=c.position;
                cell[0]=(cell[0]&~4095)+2048;
                cell[2]=(cell[2]&~4095)+2048;
                c.position[1]=steering_tables_->roads.surface(region,cell).height+clearance->second+1000;
                c.last_clock=a.ground_spawn_clock;
                c.next_callback=c.last_clock+a.ground_wake_delay+0x100000/c.motion.cruise;
                c.motion.requested=c.motion.cruise;
                a.ground_start_phase=1;
                a.ground_body={};a.ground_body.yaw=c.motion.yaw;
                a.ground_motion.grounded=true;
            }
        }
    }
    // While waiting for the first return callback the attachment still
    // settles. Never integrate the body beyond this simulation field.
    if(a.ground_start_phase==1 && world.retail) {
        while(a.ground_body_clock<=now && a.ground_body_clock<c.next_callback) {
            const int when=a.ground_body_clock;
            steering::advance_position(c.position,c.fraction,c.motion.velocity,when-c.last_clock);
            c.last_clock=when;
            steering::Vector raw{};
            for(int i=0;i<3;++i)raw[i]=std::int32_t(std::uint32_t(c.position[i])*256);
            const auto ground=world.retail->sweep(region,raw,{0,-256,0},0x400000,{8192,8192,8192},true);
            a.ground_body.update(*steering_tables_,clearance->second+50,
                ground.tick==CollisionHit::miss?-1:ground.tick,ground.normal,
                c.motion.velocity,a.ground_motion.grounded);
            a.ground_body_field+=2;
            a.ground_body_clock=int(pal_clock(a.ground_body_field));
        }
        if(c.next_callback<=now)a.ground_start_phase=2;
    }
    bool joined=false;
    while(c.next_callback<=now) {
        const int when=c.next_callback;
        steering::advance_position(c.position,c.fraction,c.motion.velocity,when-c.last_clock);c.last_clock=when;
        const auto target=position_at(b,when);
        auto cell=target;cell[0]=(cell[0]&~4095)+2048;cell[2]=(cell[2]&~4095)+2048;
        const auto surface=steering_tables_->roads.surface(region,cell);
        const int lane=steering_tables_->roads.lane(surface,cell,0);
        auto plan=steering::ground_return(*steering_tables_,c.position,target,c.motion.requested,c.motion.cruise,
            c.motion.yaw,false,lane,surface.height,clearance->second);
        // 800ba534 switches to internal command3. 800bcab8 then forces
        // speed/velocity to zero and waits120; it does not report arrival.
        if(plan.rejected) {
            c.active=false;c.motion.requested=0;c.motion.velocity={};c.next_callback=when+120;
            a.ground_mode=3;a.velocity={};
            a.position={double(c.position[0]),double(c.position[1]),double(c.position[2])};
            return true;
        }
        c.motion.requested=plan.speed;c.motion.yaw=plan.yaw;c.motion.velocity=plan.velocity;
        c.next_callback=when+plan.interval;
        if(plan.joined) {
            auto& r=c.road;r.active=true;r.region=region;r.position=c.position;r.fraction=c.fraction;
            r.velocity=plan.velocity;r.endpoint=plan.endpoint;r.heading=plan.heading;r.yaw=plan.yaw;
            r.action=1;r.remaining=plan.remaining;r.speed=plan.speed;r.cruise=c.motion.cruise;
            r.clearance=clearance->second;r.interval=plan.interval;r.previous_clock=when;r.next_clock=c.next_callback;
            r.bucket_position=c.position;r.bucket_clock=when;
            a.ground_mode=0;c.active=false;joined=true;break;
        }
    }
    auto position=c.position,fraction=c.fraction;
    steering::advance_position(position,fraction,c.motion.velocity,now-c.last_clock);
    a.position={double(position[0]),double(position[1]),double(position[2])};
    a.velocity={c.motion.velocity[0]*velocityScale,c.motion.velocity[1]*velocityScale,c.motion.velocity[2]*velocityScale};
    a.yaw=c.motion.yaw*tau/65536;
    if(joined)movementComplete(a.id);
    return true;
}

bool Scenario::begin_road(MissionActor& a,int now) {
    auto& control=a.steering;
    auto& road=control.road;
    if (!road.active) {
        const auto height=steering_tables_->road_clearance.find(a.model);
        const int region=steering_tables_->roads.camera_region(to_integer(a.position));
        road.region=region;
        // A vehicle appearing on a road is already moving when its first
        // field is drawn. Never backdate a later order or a road rejoin.
        const bool fresh=a.ground_spawn_ready && a.ground_spawn_road &&
            !a.ground_motion_active && !control.active &&
            (fields_<2 || a.ground_spawn_clock>=int(pal_clock(fields_-2)));
        if (height==steering_tables_->road_clearance.end() ||
            !road.begin(steering_tables_->roads,region,to_integer(a.position),a.spawn_yaw,
                        int(speeds[a.id]),height->second,fresh?a.ground_spawn_clock:now)) {
            // 800b8228 forces a non-road constructor placement into stopped
            // internal order3 unless an explicit OffRoad/OnRoad order is pending.
            road.unhandled=true;a.ground_mode=3;a.velocity={};
            return false;
        }
        a.guns={}; a.guns.profile=control.profile_flags;a.guns.mounts=control.weapons;a.guns.skill=control.departure;
    }
    return true;
}
void Scenario::removeRoadVehicle(MissionActor& a) {
    // 800bcef0 queues command 1. MoveCarFast preserves it at 800b8968.
    // 800b7978 then calls 800a2c78 with a real loss, including subscriptions.
    auto& road=a.steering.road;
    street_signals_.release(road);
    road.active=false;
    a.position=flight_math::world_vec(road.position);
    a.velocity={};
    a.active=false;a.destroyed=true;a.hull=0;
    removePlaced(a);
    if(objects[a.id].team>=0)updateTeam(objects[a.id].team,a.id,false);
}

bool Scenario::roadDestination(const FlightWorld& world,const steering::Vector& position,
                               steering::Vector& destination,bool route) const {
    // 800bac70 and 800bac7c query the padded grid twice. The gate driver
    // keeps its own lane region at +0x14d even when the position has crossed.
    const auto& map=steering_tables_->roads;
    const int source=map.camera_region(position),target=map.camera_region(destination);
    if(source==target)return false;
    if(route) {
        const int gate=dome_route(world.retail->gates,source,target,int(world.dome_domains.size()));
        destination=gate<0?position:dome_corridor(world.retail->gates[gate]);
    }
    return true;
}

bool Scenario::steer_road(MissionActor& a,const MissionActor& b,const FlightWorld& world) {
    auto& control=a.steering;
    auto& road=control.road;
    if (road.unhandled) {a.velocity={};return true;}
    if (steering_tables_->roads.regions.empty()) return false;
    const int now=std::lround(clock*1040);
    if(!begin_road(a,now))return true;
    while (road.next_clock<=now) {
        const int when=road.next_clock;
        road.advance_clock(when);
        const bool attack=a.order==2;
        const auto& t=b.steering.road;
        int target_speed=t.active?steering::length(*steering_tables_,t.velocity):-1;
        auto destination=movement_destination(a,b,when);
        auto order=attack?RoadOrder::attack:RoadOrder::move;
        const bool escort=a.order==3 && objects[b.id].kind!=-2;
        const bool fast=a.order==35 || a.order==8 || a.order==48;
        const bool remote=roadDestination(world,road.position,destination,fast || escort || attack);
        // 800baac0 leaves the speed sentinel at -1 for a waypoint or
        // a remote destination. Only a local actor reaches 800bea14.
        if(attack) {
            target_speed=-1;
            if(!remote && objects[b.id].kind>=0 && b.active) {
                // 800bac30 discards vertical speed even for an airborne
                // target. The close-following rule consumes this magnitude.
                auto velocity=t.active?t.velocity:b.steering.active?b.steering.motion.velocity:
                    to_integer(flight_math::scale(b.velocity,1/velocityScale));
                velocity[1]=0;
                target_speed=steering::length(*steering_tables_,velocity);
                if(!a.disabled)approach_attack(a,b,when,road.position,destination);
            }
            if(control.type==125 || control.type==220)fire_bike(a,b,world,when,road.region);
        }
        if((fast || escort) && remote)target_speed=-1;
        if(fast) {
            // 800b8944 temporarily selects command 4 for MoveCarFast, but
            // only actual Flee/GoCrazy pass through 800be7dc's reflection.
            order=RoadOrder::fast;
            if(a.order!=35 && control.type!=0 && control.type!=19) {
                for(int axis:{0,2})destination[axis]=2*road.position[axis]-destination[axis];
                destination[1]=road.position[1];
            }
        } else if(escort) {
            // 800beadc: catch up when behind, slow down when pulling away.
            order=RoadOrder::patrol;
            const int x=destination[0]-road.position[0],z=destination[2]-road.position[2];
            const int range=std::max(std::abs(x),std::abs(z))+std::min(std::abs(x),std::abs(z))/2;
            const auto dot=std::int64_t(x)*road.velocity[0]+std::int64_t(z)*road.velocity[2];
            if(!remote) {
                auto velocity=t.active?t.velocity:to_integer(flight_math::scale(b.velocity,1/velocityScale));
                velocity[1]=0;
                target_speed=steering::length(*steering_tables_,velocity);
            }
            if(remote || (range>16384 && dot>=0)) {
                order=RoadOrder::catch_up;target_speed+=1000;
            } else if(range>16384)target_speed/=2;
        }
        if((road.position[0]>>14)!=(road.bucket_position[0]>>14) ||
           (road.position[2]>>14)!=(road.bucket_position[2]>>14))road.bucket_clock=when;
        road.bucket_position=road.position;
        auto traffic=road_traffic(a.id,when);
        const int old_region=road.region;
        if (!road.plan(*steering_tables_,road.region,destination,target_speed,order,&traffic)) {
            if(road.action==RoadDriver::lost_lane) {
                removeRoadVehicle(a);
                return true;
            }
            street_signals_.release(road);
            road.active=false;road.unhandled=true;
            return false;
        }
        if(road.region!=old_region)regionChanged(when); // 800c4e28
        road.next_clock+=road.interval;
    }
    road.advance_clock(now);
    a.position={double(road.position[0]),double(road.position[1]),double(road.position[2])};
    a.velocity={road.velocity[0]*velocityScale,road.velocity[1]*velocityScale,road.velocity[2]*velocityScale};
    a.yaw=road.yaw*tau/65536;
    return true;
}

void Scenario::steer_other(MissionActor& a,const MissionActor& b,double dt,const FlightWorld* world) {
    using namespace flight_math;
    Vec3 delta=sub(b.position,a.position);
    if(a.order==55 && !a.ground_mode)delta=add(delta,world_vec(a.move_offset));
    const double range=length(delta);
    if(a.actor_class==12 || a.order==43) {
        if(!steering_tables_) return;
        auto& state=camera_motion[a.id];
        const int now=int(std::int64_t(fields_)*1040/50);
        const auto drift=world && world->space ? relative_motion : steering::Vector{};
        if(!state.initialized)state.start(fixed(a.position),0,drift);
        bool arrived=camera_arrived[a.id];
        const auto target=b.active || objects[b.id].kind==-2?b.position:b.spawn;
        advance_camera_motion(*steering_tables_,state,now,a.order_generation,a.order==43 && a.target>=0,
                              fixed(target),camera_speed[a.id],objects[b.id].kind==-2,drift,arrived);
        const bool just_arrived=arrived && !camera_arrived[a.id];
        camera_arrived[a.id]=arrived;
        auto position=state.position,fraction=state.fraction;
        steering::advance_position(position,fraction,state.velocity,now-state.last);
        a.position=world_vec(position);
        a.velocity=world_vec(state.velocity,velocityScale);
        if(just_arrived) {
            const auto previous=action_clock_;action_clock_=state.last;
            actorConditionChanged(26,a.id);action_clock_=previous;
            // An arrival callback that queued another MoveCamera changes
            // the next interval from 500 to 1 (MAING 8006f65c..8006f674).
            if(state.generation!=a.order_generation)state.next=state.last+1;
        }
        return;
    }
    const int movement_order=a.actor_class==4 && a.ground_mode?a.ground_mode:a.order;
    if(movement_order==8) delta=scale(delta,-1);
    if(movement_order!=2 && movement_order!=3 && movement_order!=4 && movement_order!=8 &&
       movement_order!=22 && movement_order!=30 && movement_order!=35 && movement_order!=55) return;
    const bool attacking=a.order==2 && !a.ground_mode;
    const bool gunship=a.actor_class==1;
    const bool ground=a.actor_class==4;
    double cruise=speeds[a.id];
    // The PAL neutral patrol trace settles at speed 1,580–1,603 for the
    // civilian tug and 10,991 for the Havoc waypoint order.
    if(gunship && !attacking) cruise=std::min(cruise,11000.);
    if(a.actor_class==3 && !attacking) cruise/=10;
    if((a.id==player_id && !cinematic) || cruise<=0) return;
    Vec3 direction=unit(delta);
    double travel=cruise*velocityScale;
    const double standOff=objects[b.id].kind==-2 ? 0 : b.radius+a.radius;
    travel=std::min(travel,std::max(0.0,(range-standOff)/dt));
    const double desiredYaw=std::atan2(direction.x,direction.z);
    const double difference=std::remainder(desiredYaw-a.yaw,tau);
    double angularRate=turn_rates[a.id];
    if(angularRate<=0) angularRate=tau; // Road units steer to a lane heading.
    a.yaw+=std::clamp(difference,-angularRate*dt,angularRate*dt);
    double horizontal=std::hypot(direction.x,direction.z);
    Vec3 desired{std::sin(a.yaw)*horizontal*travel,direction.y*travel,std::cos(a.yaw)*horizontal*travel};
    if(ground && world) desired.y=0;
    // In the original, target changes preserve momentum; a stopped ship
    // does not acquire its cruise speed on its first AI update.
    double response=1-std::exp(-dt*(a.actor_class==3?0.85:1.3));
    a.velocity=add(a.velocity,scale(sub(desired,a.velocity),response));
    Vec3 next=add(a.position,scale(a.velocity,dt));
    if(world && aircraft_body(a,*world)) {
        // Orders with a floating-point controller share the same physical
        // contact. Preserve their continuous position on an unobstructed step.
        auto position=to_integer(a.position),fraction=fixed(sub(a.position,world_vec(position)),256);
        auto velocity=fixed(a.velocity,1/velocityScale);
        if(advance_aircraft_body(a,*world,int(std::lround(dt*1040)),position,fraction,velocity)) {
            next=add(world_vec(position),world_vec(fraction,1./256));
            a.velocity=world_vec(velocity,velocityScale);
        }
    }
    a.position=next;
    if (ground && world && world->ground_height && !world->space && steering_tables_ &&
        (a.steering.type==125 || a.steering.type==140)) {
        const auto model=steering_tables_->road_clearance.find(a.model);
        if (model!=steering_tables_->road_clearance.end())
            a.position.y=world->ground_height(a.position.x,a.position.z)+model->second;
    }
    if (a.steering.type==125 && ground && steering_tables_ && world && world->retail) {
        if (!attacking) return;
        auto& control=a.steering;
        const int now=std::lround(clock*1040);
        if (control.reference!=a.target || control.generation!=a.order_generation) {
            control.reference=a.target;
            control.generation=a.order_generation;
            control.next_callback=now;
            a.guns.profile=control.profile_flags;
            a.guns.mounts=control.weapons;
            a.guns.skill=control.departure;
        }
        // The road controller schedules its next lane step in 1/256 world units.
        const int interval=0x100000/std::max(1,int(speeds[a.id]));
        while (control.next_callback<=now) {
            const int when=control.next_callback;
            control.next_callback+=interval;
            fire_bike(a,b,*world,when,world->region);
        }
        return;
    }
    if(!attacking) return;
    weapon_cooldown[a.id]-=dt;
    if(weapon_cooldown[a.id]>0 || range>40000*velocityScale/1.04 || std::abs(difference)>0.35) return;
    if(world && world_crossing(a.position,sub(b.position,a.position),*world).fraction<1) return;
    // MAING 0x8006d870..0x8006d8a0 supplies the weapon transform
    // and 40,000 raw speed. A turning aircraft can fire past its target.
    auto aim=unit(sub(b.position,a.position));
    const double flat=std::hypot(aim.x,aim.z);
    Vec3 gun{std::sin(a.yaw)*flat,aim.y,std::cos(a.yaw)*flat};
    rounds_.push_back({a.position,scale(gun,40000*velocityScale),1/1.04,a.id});
    weapon_cooldown[a.id]=.30;
}

void Scenario::advance_rounds(const FlightWorld* world,int before_callback) {
    using namespace flight_math;
    const int field_start=pal_clock(fields_-1);
    // A later barrel can reach an aircraft first. Keep the exact sweep
    // times within this pass, including launch order on equal ticks.
    struct CannonHit { int at,shooter;FlightImpact impact; };
    std::vector<CannonHit> pending;
    auto deliver=[&] {
        if(pending.empty())return;
        const auto previous=action_clock_;
        for(const auto& h:pending) {
            action_clock_=h.at;
            steering::next_random(steering_random_);
            damage(h.impact.actor_id,h.impact.damage,h.shooter);
            round_impacts_.push_back(h.impact);
        }
        action_clock_=previous;
        pending.clear();
    };
    for(auto& shot:rounds_) {
        const bool scripted_epp=shot.weapon==FlightWeapon::epp && scriptedCamera();
        const bool scripted_missile=shot.weapon==FlightWeapon::missile && scriptedCamera();
        // Resolve filmed volleys up to the pilot deadline. A transport
        // needs to see a mount hit before testing its current group lock.
        // A paired vehicle laser can also hit on the pilot's own tick.
        // An EPP hit on the same tick goes after the pilot.
        const bool volley=shot.shooter>=0 &&
            (shot.weapon==FlightWeapon::cannon || shot.weapon==FlightWeapon::laser) &&
            (((cast_combat() || movie_ground_combat()) && actors[shot.shooter].actor_class==1) ||
             (shot_ && shot_->cast==Cast::armed_group && actors[shot.shooter].actor_class==3) ||
             (cinematic && custom_required<0 && shot.weapon==FlightWeapon::laser &&
              actors[shot.shooter].actor_class==4 && (shot.type==10 || shot.type==16)));
        // 800b1ff4 consumes one draw on actor contact before damage.
        // Both aircraft and Raptor cannon can hit between pilot calls.
        const bool movie_cannon=movie_ground_combat() && shot.weapon==FlightWeapon::cannon &&
            shot.shooter>=0 && (pilot_body(actors[shot.shooter]) ||
                (actors[shot.shooter].actor_class==15 && actors[shot.shooter].model==2927));
        if(before_callback>=0 && !scripted_epp && !scripted_missile && !volley &&
           !movie_cannon && !shot.guide_period)continue;
        const int end=before_callback>=0?before_callback-int(scripted_epp):int(source_clock());
        const auto visual=missile_visual(shot.type);
        const bool contact_visible=shot.weapon!=FlightWeapon::missile || !world || !world->effect_visible ||
            world->effect_visible(shot.position,visual.model,visual.scale);
        // Presentation only: an NPC missile contact in the Hor+ side area.
        const bool contact_wide=!contact_visible && world->wide_visible &&
            world->wide_visible(shot.position,visual.model,visual.scale);
        const int begin=std::max(field_start,shot.launch_clock+shot.age_clock);
        const int life_left=std::max(0,int(std::lround(shot.remaining*1040)));
        const int ticks_to_run=std::clamp(end-begin,0,life_left);
        const int old_age=shot.age_clock;
        shot.age_clock+=ticks_to_run;
        double remaining=ticks_to_run/1040.,consumed=0;
        shot.remaining=(life_left-ticks_to_run)/1040.;
        bool terminated=false;
        while(remaining>1e-10) {
            const int elapsed=int(std::lround(consumed*1040));
            const int age=old_age+elapsed;
            int ticks=std::max(1,int(std::lround(remaining*1040)));
            // Sweep the incoming velocity up to each PAL maintenance
            // deadline, even when a native field straddles it.
            if(shot.guide_period)ticks=std::min(ticks,shot.guide_period-age%shot.guide_period);
            const double interval=shot.guide_period?ticks/1040.:remaining;
            const Vec3 delta=scale(shot.velocity,interval);
            Vec3 normal{};double first=miss;
            if(shot.world_contact && world && world->retail)
                first=retail_projectile_world(*world,shot.position,shot.velocity,ticks,shot.wall_half,
                    &normal,shot.wall_region,elapsed+ticks<life_left &&
                    (shot.weapon==FlightWeapon::cannon || shot.weapon==FlightWeapon::laser));
            else if(shot.world_contact && world){const auto c=world_crossing(shot.position,delta,*world);first=c.fraction;normal=c.normal;}
            int hit=-1;
            auto ignored=[&](int id){
                return (shot.paired_target>=0 && id!=shot.paired_target) ||
                    std::find(shot.ignored_actors.begin(),shot.ignored_actors.end(),id)!=shot.ignored_actors.end();
            };
            const unsigned collision_class=shot.collision_class?shot.collision_class:projectile_class(actors[shot.shooter].collision_class);
            for(auto& a:actors) {
                if(!a.active || !a.arn_collision || a.id==shot.shooter || a.radius<=0 || ignored(a.id))continue;
                // steer() already advanced moving aircraft to the field end.
                // Sweep from the start of the shot's remaining interval.
                auto start=before_callback>=0 || shot.guide_period?world_vec(position_at(a,begin+elapsed)):
                    (a.actor_class==1 || a.actor_class==3) && a.steering.active
                    ?sub(a.position,scale(a.velocity,remaining)):a.position;
                start.y+=a.collision_y_offset();
                const double f=world && world->retail
                    ?retail_projectile_actor(*world->retail,collision_class,shot.position,shot.velocity,ticks,shot.actor_half,
                                             a.collision_class,start,a.velocity,a.collision_half,shot.actor_half_y)
                    :sphere_crossing(shot.position,delta,a.position,a.radius);
                if(f<first){first=f;hit=a.id;normal={};}
            }
            for(std::size_t i=0;i<civilians.slots.size();++i) {
                const int id=AmbientTraffic::first_id+int(i);
                const auto& c=civilians.slots[i];if(!c.road.active || ignored(id))continue;
                const auto& profile=civilians.profiles[c.row];
                const Vec3 position=world_vec(c.road.position),velocity=world_vec(c.road.velocity,velocityScale);
                const double f=world && world->retail
                    ?retail_projectile_actor(*world->retail,collision_class,shot.position,shot.velocity,ticks,shot.actor_half,
                        unsigned(profile.contact),position,velocity,world_vec(profile.half),shot.actor_half_y)
                    :sphere_crossing(shot.position,delta,position,*std::max_element(profile.half.begin(),profile.half.end()));
                if(f<first){first=f;hit=id;normal={};}
            }
            if(first==miss) {
                shot.position=add(shot.position,delta);
                if(!shot.guide_period)break;
                consumed+=interval;remaining-=interval;
                if((age+ticks)%shot.guide_period || !world || !steering_tables_)continue;
                const auto& profile=world->weapon_assets.missiles.at(shot.type);
                if(shot.phase==1) {
                    if(age+ticks>profile.ignition)shot.phase=2;
                    continue;
                }
                const auto& target=actors[shot.paired_target];
                if(target.active) {
                    auto aim=position_at(target,begin+elapsed+ticks);
                    const auto origin=projectile_position(shot.position);
                    for(int i=0;i<3;++i)aim[i]-=origin[i];
                    steer_projectile(*steering_tables_,shot.launch_pose,aim,profile.turn_limit/2,0);
                }
                steering::Vector velocity{};
                for(int i=0;i<3;++i)
                    velocity[i]=((profile.cruise*shot.launch_pose[6+i])>>14)+(world->space?world->relative_motion[i]:0);
                shot.velocity=world_vec(velocity,velocityScale);
                shot.phase=3;
                continue;
            }
            shot.position=add(shot.position,scale(delta,first));consumed+=interval*first;remaining-=interval*first;
            const int elapsed_hit=int(std::lround(consumed*1040));
            FlightImpact impact{shot.position,shot.velocity,shot.weapon,shot.type,shot.damage,hit,false,normal,false,
                                old_age+elapsed_hit,shot.launch_pose,contact_visible,contact_wide};
            if(movie_cannon && hit>=0 && hit<AmbientTraffic::first_id && pilot_body(actors[hit])) {
                const int at=begin+elapsed_hit;
                const auto where=std::upper_bound(pending.begin(),pending.end(),at,
                    [](int time,const CannonHit& h) {return time<h.at;});
                pending.insert(where,{at,shot.shooter,impact});
                shot.remaining=0;terminated=true;break;
            }
            deliver();
            // 800809d8..80080a38 creates four orbiting EPP lights even
            // outside the shot. Each takes three draws from the same
            // stream the actors will use for targeting and steering.
            if(scripted_epp && hit>=0)
                for(int i=0;i<12;++i)steering::next_random(steering_random_);
            if((scripted_missile || shot.guide_period) && steering_tables_ && hit>=0 && hit<AmbientTraffic::first_id) {
                auto& victim=actors[hit];
                if(victim.steering.active && (victim.actor_class==1 || victim.actor_class==3)) {
                    // 80074534..80074608 uses the centre at contact, before
                    // damage. The next pilot update integrates the impulse.
                    const int at=begin+int(std::lround(consumed*1040));
                    auto offset=position_at(victim,at);
                    const auto origin=projectile_position(shot.position);
                    for(int i=0;i<3;++i)offset[i]-=origin[i];
                    const auto direction=steering::normalized(*steering_tables_,offset);
                    for(int i=0;i<3;++i)victim.steering.motion.impulse[i]+=(direction[i]*50000)>>14;
                }
            }
            // 80097658 precedes damage. A fighter can consume the same
            // stream while choosing its response to this hit.
            const bool ground=scripted_missile && movie_ground_combat() && shot.shooter>=0 &&
                actors[shot.shooter].actor_class==4;
            const int contact_roll=hit>=0 && (shot.guide_period || ground) && contact_visible
                ?steering::next_random(steering_random_):-1;
            const auto previous=action_clock_;
            if(movie_cannon) {
                const auto draw=cannon_visual(shot.type,false);
                if(hit>=0)steering::next_random(steering_random_);
                else if(world && world->effect_visible && world->effect_visible(shot.position,draw.model,draw.scale))
                    for(int i=0;i<3;++i)steering::next_random(steering_random_);
                action_clock_=begin+int(std::lround(consumed*1040));
            }
            if(hit>=AmbientTraffic::first_id)damageCivilian(hit,shot.damage,false,shot.weapon);
            else if(hit>=0)damage(hit,shot.damage,shot.shooter,shot.weapon==FlightWeapon::epp);
            action_clock_=previous;
            impact.contact_roll=contact_roll;
            round_impacts_.push_back(impact);
            if(shot.weapon==FlightWeapon::missile && shot.type==10 && hit>=0) {
                shot.ignored_actors.push_back(hit);continue;
            }
            shot.remaining=0;terminated=true;break;
        }
        // 8007fd1c..80080160 schedules two jittered trail sprites every
        // 50 clocks. Account for them on simulation time, never per draw.
        if(scripted_epp) {
            const int age=terminated?round_impacts_.back().age_clock:shot.age_clock;
            if(old_age/50<age/50)deliver();
            for(int n=old_age/50;n<age/50;++n)
                for(int i=0;i<6;++i)steering::next_random(steering_random_);
        }
        if(shot.remaining<=0 && !terminated) {
            deliver();
            round_impacts_.push_back({shot.position,shot.velocity,shot.weapon,shot.type,shot.damage,-1,true,{},false,shot.age_clock,shot.launch_pose});
        }
    }
    deliver();
    rounds_.erase(std::remove_if(rounds_.begin(),rounds_.end(),[](const Round& s){return s.remaining<=0;}),rounds_.end());
}

} // namespace woj::mission
