#include "turret-effects.hpp"
#include "scenario.hpp"
#include "lap_display.hpp"
#include "civilian_effects.hpp"
#include "asteroid.hpp"
#include "flight_geometry.hpp"
#include "gate_crossing.hpp"
#include "aircraft_schedule.hpp"
#include "target_scan.hpp"
#include "ground_placement.hpp"
#include "drawable_residue.hpp"
#include "scene_timing.hpp"
#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <unordered_map>

namespace woj::mission {
namespace {
using Bytes = Scenario::Bytes;
using Index = std::unordered_map<int, int>;
// MAING 80098d4c uses the map loader's padded rectangle. Neither the
// authored bounds nor the collision, navigation or display region changes.
Aabb loaded_region(Aabb box) {
    constexpr int cell=131072,limit=8192000;
    if(box.min.x>0)box.min.x-=cell;
    if(box.min.z>0)box.min.z-=cell;
    if(box.max.x<limit)box.max.x+=cell;
    if(box.max.z<limit)box.max.z+=cell;
    return box;
}
void setup_player_collider(MissionActor& actor,bool set_radius=true) {
    const auto body=player_collider(actor.model);
    const double half=body.actor_half;
    actor.collision_half={half,half,half};
    actor.collision_class=body.actor_class;
    if(set_radius)actor.radius=half;
}
constexpr double placed_margin=500.;
constexpr double tau = 6.2831853071795864769;

std::string stringAt(const Bytes& data, int at) {
    if (at < 0 || std::size_t(at) >= data.size()) throw std::runtime_error("Mission string outside resource");
    auto first = data.begin() + at;
    auto end = std::find(first, data.end(), 0);
    if (end == data.end()) throw std::runtime_error("Unterminated mission string");
    return {first, end};
}
Vec3 pointAt(const Bytes& data, int at) {
    return {double(mission_word(data, at)), double(mission_word(data, at+4)), double(mission_word(data, at+8))};
}
int resolve(const Index& index, int raw) {
    auto entry = index.find(raw);
    if (entry == index.end()) throw std::runtime_error("Invalid cross-reference in PAL mission");
    return entry->second;
}

}

Scenario::Scenario(const Bytes& data, const Bytes& objectives, const Profiles& profiles, const FlightWorld* world,bool skip_flyin,const AmbientTraffic* initial_traffic,int selected_difficulty,bool staged_entry,int required,bool editor,bool movie) : difficulty(selected_difficulty),cinematic(movie),world_(world) {
    if(difficulty<0 || difficulty>2)throw std::runtime_error("Invalid PAL difficulty");
    steering_tables_=world?world->math_tables:nullptr;
    auto program = decode_program(data);
    custom_required=required;
    if(required<0 && !editor && (movie || data.size()==9176))
        timing_script_=crc32(0,data.data(),data.size());
    if(custom_required>=0)use_authored_conditions();
    original_player=player_id=program.player;
    viewpoint=player_id;
    const int count = static_cast<int>(program.objects.size());
    if (count < 5) throw std::runtime_error("No player in PAL mission");
    objects.resize(count); actors.resize(count); speeds.resize(count); weapon_cooldown.resize(count);
    turn_rates.resize(count);
    camera_arrived.resize(count); camera_speed.resize(count);
    camera_motion.resize(count);
    Index entityOffsets;
    const auto& offsets = program.objects;
    for (int i=0; i<count; ++i) {
        int off=offsets[i];
        entityOffsets.emplace(off,i);
        auto& object=objects[i]; auto& actor=actors[i];
        actor.id=i; object.kind=mission_word(data,off+4);
        if (object.kind>=0) {
            if (object.kind!=i) throw std::runtime_error("Unexpected PAL entity identity");
            actor.actor_class=data.at(off+9);
            if(actor.actor_class==6 || actor.actor_class==16) actor.steering.placed_flags=data.at(off+11);
            actor.requires_scan=target_requires_scan(actor.actor_class,data.at(off+11));
            actor.model=mission_word(data,off+12); actor.hierarchy=mission_word(data,off+16); actor.shape_tree=mission_word(data,off+20);
            actor.position=actor.spawn=pointAt(data,off+28);
            actor.spawn_yaw=mission_half(data,off+40);
            object.flags=data.at(off+8);
            // MAING 800885dc reads the original MOB byte +10, before
            // masking departure bits. +11 holds unrelated placement flags.
            object.placement_flags=data.at(off+10);
            actor.yaw=actor.spawn_yaw * tau / 65536;
            int type=mission_word(data,off+64);
            const bool craft=actor.actor_class==1 || actor.actor_class==3 || actor.actor_class==4 || actor.actor_class==15;
            if(actor.actor_class==0 || actor.actor_class==13 || actor.actor_class==14) actor.side=0;
            if(actor.actor_class==5) {
                const int mask=data.at(off+11)&240;
                actor.side=mask==16 ? 0 : mask==32 ? 1 : mask==64 ? 2 : mask==128 ? 3 : mask;
            }
            actor.profile = i==player_id ? 1421 : craft ? 1275+type : -1;
            if(actor.actor_class==5) {
                const int row=placed_turret_row(type);
                if(row<0 || row>=int(placed_turret_rows.size()))throw std::runtime_error("Unknown placed turret row");
                actor.steering.type=type;actor.steering.placed_flags=data.at(off+11);
                actor.steering.spawn_yaw=actor.spawn_yaw;actor.steering.departure=data.at(off+10)&7;
                const auto& spec=placed_turret_rows[row];
                actor.max_hull=spec.hull*(row==2 && world_ && world_->space?3:1);
                actor.collision_half={double(spec.half[0]),double(spec.half[1]),double(spec.half[2])};
                actor.radius=std::max({spec.half[0],spec.half[1],spec.half[2]});
                constexpr unsigned classes[]{0x1000000,0x8000000,0x4000000,0x2000000};
                actor.collision_class=actor.side>=0 && actor.side<4?classes[actor.side]:0;
            }
            const bool stock_player=i==player_id && required<0 && !editor && !movie;
            auto profile=profiles.find(actor.profile);
            if (profile!=profiles.end()) {
                auto& p=profile->second;
                actor.steering.configure(p,type,actor.spawn_yaw,data.at(off+10),data.at(off+11));
                if(craft) actor.side=actor.steering.profile_flags&3;
                actor.name=stringAt(p,124);
                actor.combat_strength=mission_word(p,120);
                if((actor.actor_class==1 || actor.actor_class==3 || actor.actor_class==4) && p.size()>=120) {
                    for(int k=0;k<4;++k)actor.special_effects[k]=mission_word(p,104+k*4);
                    // Ground MOB 800b6438 attaches SHP effects but does not
                    // register the aircraft constructor's persistent point light.
                    if(actor.actor_class!=4)actor.engine_light=craft_light(actor.special_effects);
                }
                // MAING 80070aa8..80070adc assigns two independent aircraft pools.
                actor.shield_reference=mission_half(p,8); // 800764a0 on every difficulty.
                actor.max_epp_resistance=mission_half(p,10);
                actor.max_hull=(actor.actor_class==1 || actor.actor_class==3)
                    ? actor.shield_reference : actor.max_epp_resistance;
                actor.evasion.threshold=mission_half(p,12);
                actor.radius=std::max({mission_half(p,14),mission_half(p,16),mission_half(p,18)});
                actor.collision_class=craft_collision_class(actor.actor_class,mission_word(p,0));
                if (actor.collision_class)
                    actor.collision_half={double(mission_half(p,14)),double(mission_half(p,16)),double(mission_half(p,18))};

                // Keep authored movies, custom missions and editor placement previews unchanged.
                if(i==player_id && !stock_player)setup_player_collider(actor,false);
                speeds[i]=mission_word(p,72);
                turn_rates[i]=mission_word(p,80)*tau/65536*50;
                actor.hostile=(actor.profile==1400 || actor.profile==1404 || actor.profile==1405);
            } else if (craft) throw std::runtime_error("Missing original craft profile " + std::to_string(actor.profile));
            if (actor.actor_class==6 || actor.actor_class==16) {
                const bool orbital=actor.actor_class==16;
                actor.medium_placement=!orbital && mission_half(data,off+66)!=0;
                // MAING 8006c934 passes MOB+20 as health, and MOB+16 as the replacement SHP.
                actor.max_hull=mission_word(data,off+20);
                actor.shape_tree=0;
                const auto& shape=profiles.at(actor.model);
                const int scale=mission_half(shape,2);
                auto half=[&](int offset) {
                    return static_cast<std::int16_t>(mission_half(shape,offset))*scale/256+placed_margin;
                };
                actor.collision_half={half(0x22),half(0x24),half(0x26)};
                if(orbital) {
                    // Orbital overlay 800c812c: unrotated SHP extents. The 7000-strength
                    // defender uses its own anchor and fixed 28000 half-size.
                    if(actor.protected_structure()) {
                        actor.position=actor.spawn={325000,638000,-388000};
                        actor.collision_half={28000,28000,28000};
                    }
                } else if (!(data.at(off+11)&32)) std::swap(actor.collision_half.x,actor.collision_half.z);
                actor.radius=std::max({actor.collision_half.x,actor.collision_half.y,actor.collision_half.z});
                switch(data.at(off+11)&15) {
                case 1: actor.collision_class=0x1000000;actor.side=0;break;
                case 2: actor.collision_class=0x8000000;actor.side=1;break;
                case 4: actor.collision_class=0x4000000;actor.side=2;break;
                case 8: actor.collision_class=0x2000000;actor.side=3;break;
                default: throw std::runtime_error("Unknown PAL placed-object side");
                }
            }
            // MAING player-capacity global 800b5708, selected by 80040166. The player
            // overlay owns this pool separately from the matching NPC craft.
            if(i==player_id) {
                // The current player owns a collider even if no NPC CFT 1421 was imported.
                if(stock_player)setup_player_collider(actor);
                actor.max_hull=player_max_hull(player_vehicle(actor.model),difficulty);
            }
            if(i==player_id || profile==profiles.end())actor.max_epp_resistance=actor.max_hull;
            actor.restore_hull();
            actor.spawn_flags=actor.steering.placed_flags;
        } else if (object.kind==-2) {
            object.flags=mission_word(data,off+8);
            object.point=pointAt(data,off+12);
            actor.position=actor.spawn=object.point;
        }
    }
    // The editor needs authored poses, including dormant actors. Stop before
    // installing triggers, creating traffic or executing any startup actions.
    if(editor) {
        for(int i=0;i<count;++i)actors[i].active=objects[i].kind>=0 && actors[i].model!=0;
        return;
    }
    for (int i=0;i<count;++i) {
        auto& object=objects[i];
        if (object.kind==-1) {
            int groupSize=mission_word(data,offsets[i]+8);
            if (groupSize<1 || groupSize>count) throw std::runtime_error("Invalid PAL actor group size");
            for(int k=0;k<groupSize;++k)
                object.members.push_back(resolve(entityOffsets,mission_word(data,offsets[i]+12+k*4)));
        } else if (object.kind!=-5) object.members.push_back(i);
    }
    for (int off : program.messages) {
        int i=static_cast<int>(radio.size());
        radio.push_back({i,mission_word(data,off),mission_half(data,off+8),
                         static_cast<std::int16_t>(mission_half(data,off+10)),
                         false,stringAt(data,mission_word(data,off+4))});
    }
    triggers = std::move(program.events);
    lap_target=lap_target_clock(triggers);
    if(world_)script_region_=world_->region;
    has_urban_tests_=custom_required<0 && std::any_of(triggers.begin(),triggers.end(),
        [](const auto& t){return t.test==21 || t.test==22;});
    // Resident8001c2b8 builds800518b4 from every authored CompleteObjective
    // action; MAING800981b0 copies it to the statistics denominator mask.
    for(const auto& event:triggers)for(const auto& action:event.actions)
        if(action.code==10 && !action.args.empty() && action.args[0]>=0 && action.args[0]<32)
            objective_total_mask|=std::uint32_t(1)<<action.args[0];
    // Resident 8001c2f8 records waypoint berths during mission loading.
    for(const auto& event:triggers) {
        if(event.test!=4 && event.test!=31)continue;
        const int id=event.args.at(1);
        if(id<0 || std::size_t(id)>=objects.size() || objects[id].kind!=-2)continue;
        auto point=actors[id].spawn;
        if(event.test==31)point=flight_math::add(point,{double(event.args[5]),double(event.args[6]),double(event.args[7])});
        for(const auto& action:event.actions)if(action.code==29)berths.push_back({point});
    }
    counts.resize(triggers.size());
    int english=mission_word(objectives,0);
    for(int i=0;i<32;++i) objective_text[i]=stringAt(objectives,mission_word(objectives,english+4*i));
    // The loader dispatches mode 0 before resetting the gameplay clock. In
    // ordinary deployment the resident running loop dispatches modes 1 and 2.
    activateEntry(0);
    // The player's attached gun draws its initial deadline during mode 0.
    // Civilian slots follow it and precede the mode 1 appearances.
    if(initial_traffic) {
        civilians=*initial_traffic;
        civilians.start(steering_random_,0);
        for(auto& slot:civilians.slots)slot.schedule_order=++turret_schedule_order_;
    }
    if(staged_entry) {entry=Entry::prepared;return;}
    activateEntry(1);
    // Movie scripts explicitly arm their own events, including slot 2
    // when used. Only playable missions get the resident mode-2 handoff.
    if(movie)return;
    // The direct playable launch skips the fly-in between startup events 1 and 2.
    // Story 25 event 2 cancels event 4, which normally hands the view back first.
    if(skip_flyin)returnPlayerView();
    activateEntry(2);
}

const std::vector<int>& Scenario::members(int reference) const {
    static const std::vector<int> empty;
    const int id=resolveActor(reference);
    return id<0 ? empty : objects.at(id).members;
}
int Scenario::live(int reference) const {
    reference=resolveActor(reference);
    if(reference<0) return -1;
    if(objects.at(reference).kind==-5) return objects[reference].leader;
    if(objects.at(reference).kind==-2) return reference;
    for(int i:members(reference)) if(actors[i].active) return i;
    return -1;
}
void Scenario::adopt_player(int id) {
    // The player record set up as in the constructor (profile 1421, player
    // collider, the 800b5708 capacity for the new vehicle). The previous
    // player record was removed by its own script action.
    auto& a=actors.at(std::size_t(id));
    if(custom_required>=0 && id!=player_id) {
        actors.at(player_id).active=false;
        for(auto& object:objects) {
            if(object.kind!=-1 && object.kind!=-5)continue;
            for(auto& member:object.members)if(member==player_id)member=id;
            if(object.leader==player_id)object.leader=id;
        }
        unregisterTarget(player_id);
        for(auto& other:actors) {
            if(other.target==player_id)other.target=id;
            if(other.ground_target==player_id)other.ground_target=id;
        }
    }
    // A disc event may start a tracking shot after creating the new
    // vehicle. Keep that camera until the script hands control back.
    const bool keep_view=custom_required<0 && view_mode!=0 &&
                         viewpoint!=player_id && view_target!=player_id;
    player_id=id;
    if(!keep_view)returnPlayerView();
    a.profile=1421;a.side=0;a.hostile=false;
    setup_player_collider(a);
    a.max_hull=player_max_hull(player_vehicle(a.model),difficulty);
    a.max_epp_resistance=a.max_hull;
    a.restore_hull();
}
int Scenario::waypointActor() const { return live(actors[player_id].target); }
Vec3 Scenario::waypoint() const {
    int id=waypointActor();
    return id<0 ? actors[player_id].position : actors[id].position;
}
// Only the resident running loop changes entry phase. The same event can
// run separately from a timer. Include any nested actions in this dispatch.
void Scenario::activateEntry(int id) {
    const auto first=pending_rearms.size();
    activate(id);
    for(auto i=first;i<pending_rearms.size();++i)
        pending_rearms[i].phase=id==2 ? Rearm::Phase::handoff : Rearm::Phase::opening;
}

void Scenario::activate(int id) {
    auto& t=triggers.at(id); if(t.armed) return;
    t.armed=true; t.fired=false; t.executing=false;
    if (t.test==0) fire(id);
    else if(t.test==1 || t.test==3 || t.test==38) {
        // MAING8009b814 QuickTimeRelative passes raw clock units to the
        // same timer allocator used by TimeRelative (8009b838, seconds*1000).
        t.due=double(action_clock_.value_or(source_clock()))+
              std::int64_t(t.args[0])*(t.test==38?1:1000);
        t.timer_order=++timer_sequence_;
        if(world_ && world_->drawable_residue)world_->drawable_residue->timer();
    }
    else if(t.test==2) counts[id]=2LL*t.args[1];
    else if(t.test==13) counts[id]=t.args[1];
    else if(urbanTests() && (t.test==21 || t.test==22)) {
        // 8009bebc checks the condition as soon as the subscription is armed.
        const int first=event_first,second=event_second;
        if(matches(t))fire(id);
        event_first=first;event_second=second;
    }
    else if(custom_required<0 && (t.test==17 || t.test==18)) {
        // PAL 8009b5e8 checks the flag on registration. This callback
        // has no subjects, even when its caller is an actor event.
        if(matches(t)) {
            const int first=event_first,second=event_second;
            event_first=event_second=-1;
            fire(id);
            event_first=first;event_second=second;
        }
    }
    // The original dispatcher tests Active and Inactive at registration.
    // An already satisfied condition can run before the caller's next action.
    else if((custom_required<0 && (t.test==16 || t.test==19)) ||
            t.test==20 || t.test==24 || t.test==27 || t.test==33 || t.test==34 || t.test==39 || t.test==40) {
        if(matches(t)) fire(id);
        else if(t.test==40) t.armed=false; // Nearest makes one search each activation.
    }
}
bool Scenario::cast_arrival(int activation) const {
    return shot_ && shot_->cast!=Cast::subject && shot_->cast!=Cast::pass && activation>=shot_start_;
}

bool Scenario::cast_companion(int id) const {
    return shot_ && shot_->companion==id;
}

bool Scenario::cast_combat() const {
    return shot_ && shot_->cast==Cast::combat;
}

unsigned& Scenario::combat_random(const MissionActor& a,int when) {
    return cast_combat() && cast_arrival(a.steering.activation_clock)?
        movement_random(when):steering_random_;
}

unsigned& Scenario::movement_random(int when) {
    if(!shot_ || when<shot_start_)return steering_random_;
    // A group search is driven by loss of the current target. Consume
    // one gap per appearance, search or eligible gun check. Never change
    // targets on a timer or skip a search because a hit arrived early.
    const bool search=shot_->group_search();
    while(background_index_<shot_->size) {
        const auto step=shot_->background[background_index_];
        if(!search && background_clock_+step.elapsed>when-shot_start_)break;
        background_clock_+=step.elapsed;
        ++background_index_;
        for(int i=0;i<step.count;++i)steering::next_random(cast_random_);
        // Two constructors or pilots can run on one tick with effects
        // between them. Keep the second gap for the second callback.
        if(search || ((shot_->companion>=0 || shot_->cast==Cast::appearance) &&
                      background_clock_==when-shot_start_))break;
    }
    return cast_random_;
}

void Scenario::fireTimer(int id) {
    // 8002bf04 inserts a new callback after existing entries at the same
    // deadline and priority. An older timer can cancel a lower-numbered
    // one. Recheck its identity after each action list, including re-arms.
    const auto order=triggers[id].timer_order;
    while(triggers[id].armed && triggers[id].timer_order==order) {
        int first=id;
        for(int i=0;i<int(triggers.size());++i) {
            const auto& other=triggers[i];
            if(other.armed && other.timer_order && other.due==triggers[id].due &&
               other.timer_order<triggers[first].timer_order)
                first=i;
        }
        event_first=event_second=-1;
        fire(first);
        if(first==id)break;
    }
}

void Scenario::fire(int id) {
    const auto previous_clock=action_clock_;
    const bool repeat=triggers[id].test==3;
    if(triggers[id].test==1 || repeat || triggers[id].test==38)action_clock_=std::uint32_t(triggers[id].due);
    if(shot_ && id==shot_->stop) {
        // When the whole flight disappears, the replacement group must
        // inherit the ambient sequence at the cut, including the last
        // traffic callback. Otherwise its attacks can outlast the movie.
        if(shot_->release_draws) {
            steering_random_=0;
            for(unsigned i=0;i<shot_->release_draws;++i)steering::next_random(steering_random_);
        }
        shot_=nullptr;
    }
    if(timing_script_)for(const auto& timing:shot_timings) {
        if(timing.script!=timing_script_ || id!=timing.start)continue;
        shot_=&timing;
        shot_start_=action_clock_.value_or(source_clock());
        background_clock_=background_index_=cast_random_=0;
        break;
    }
    triggers[id].armed=false; triggers[id].executing=true; fired.push_back(id);
    const auto first=event_first,second=event_second;
    bool check_activity=false;
    for(const auto& a:triggers[id].actions) {
        // MAING 8009c9f0 and 8009d594..8009d640 mark this list for
        // a second check when its actions have all run (8009dcb8).
        switch(a.code) {
        case 5: case 28: case 52: case 53: case 59: case 60:
            check_activity=custom_required<0;
            break;
        default: break;
        }
        event_first=first;event_second=second;
        action(a,&triggers[id]);
    }
    // A nested Cancel can disarm its caller while that list is running
    // (8009c654). Only an event still executing at return is latched.
    if(triggers[id].executing) {
        triggers[id].executing=false;
        triggers[id].fired=true;
    }
    // The PAL dispatcher scans dependent events after the complete action list.
    for (int i=0;i<static_cast<int>(triggers.size());++i) {
        auto& dependent=triggers[i];
        if (!dependent.armed) continue;
        if(check_activity && (dependent.test==16 || dependent.test==19)) {
            if(matches(dependent))fire(i);
            event_first=first;event_second=second;
            continue;
        }
        bool next=false;
        if (dependent.test==13 && dependent.args[0]==id) next=(--counts[i]==0);
        if (dependent.test==14 || dependent.test==15) {
            const auto& refs=dependent.args;
            if (dependent.test==14)
                next=std::all_of(refs.begin(),refs.end(),[&](int ref){return ref<0 || triggers[ref].fired;});
            else
                next=std::any_of(refs.begin(),refs.end(),[&](int ref){return ref>=0 && triggers[ref].fired;});
        }
        // A flag may be written more than once by this action list.
        // Recheck armed listeners in table order only after it finishes.
        if(custom_required<0 && (dependent.test==17 || dependent.test==18))
            next=matches(dependent);
        if (next) {event_first=-1; event_second=-1; fire(i);}
    }
    event_first=first;event_second=second;
    if(repeat) activate(id); // 800a2770 re-arms at the scheduled deadline after dependent actions.
    action_clock_=previous_clock;
}

int Scenario::resolveActor(int ref) const {
    if(custom_required>=0 && ref==original_player)
        return player_transfer>=0 ? player_transfer : player_id;
    if(ref==-1 || ref==-2) return mission_variables.at(-ref-1);
    if(ref<0) return -1;
    if(objects.at(ref).kind==-3) return event_first;
    if(objects.at(ref).kind==-4) return event_second;
    return ref;
}
void Scenario::editor_state(std::ostream& out) const {
    out<<"{\"result\":"<<int(result)<<",\"armed\":[";
    bool first=true;
    for(std::size_t i=0;i<triggers.size();++i)if(triggers[i].armed) {
        out<<(first?"":",")<<i;first=false;
    }
    out<<"],\"recent\":[";
    const auto start=fired.size()>32?fired.size()-32:0;
    for(auto i=start;i<fired.size();++i)out<<(i==start?"":",")<<fired[i];
    out<<"],\"counts\":{";first=true;
    for(std::size_t i=0;i<triggers.size();++i)if(triggers[i].test==13) {
        out<<(first?"":",")<<'"'<<i<<"\":"<<counts[i];first=false;
    }
    out<<"},\"flags\":"<<flags<<",\"variables\":["<<mission_variables[0]<<','<<mission_variables[1]<<"],\"objectives\":{";first=true;
    for(std::size_t i=0;i<objective.size();++i)if(objective[i]!=ObjectiveState::hidden) {
        out<<(first?"":",")<<'"'<<(i+1)<<"\":"<<int(objective[i]);first=false;
    }
    out<<"}}";
}

bool Scenario::flag(int index) const {
    if (index<0 || index>=64) throw std::runtime_error("Mission flag outside the two PAL flag words");
    return (flags & (std::uint64_t{1}<<index))!=0;
}
void Scenario::writeFlag(int index,bool set) {
    (void)flag(index);
    const auto mask=std::uint64_t{1}<<index;
    if(set) flags|=mask;
    else {
        flags &= ~mask;
        for (std::size_t i=0;i<triggers.size();++i)
            if (triggers[i].armed && triggers[i].test==2 && triggers[i].args[0]==index)
                counts[i]=triggers[i].args[1]*2LL;
    }
}
bool Scenario::matches(const Trigger& t) {
    auto& p=t.args;
    switch(t.test) {
    case 0: return true;
    // MAING dispatch8009b5f8/8009b630/8009b614 and table8005d150.
    case 35: return difficulty==0;
    case 36: return difficulty==1;
    case 37: return difficulty==2;
    case 1: case 3: case 38:
        event_first=event_second=-1;
        return source_clock()>=t.due;
    case 2: {
        // Polled every 500 clocks on disc, 250 in GPed. Clearing the flag reloads the full countdown.
        event_first=event_second=-1;
        auto& left=counts[&t-triggers.data()];
        if(!flag(p[0])) {left=2LL*p[1];return false;}
        return left>0 && --left==0;
    }
    case 4: case 5: case 31: case 32: {
        const bool inside=t.test==4 || t.test==31;
        const Vec3 offset=t.test>=31 ? Vec3{double(p[5]),double(p[6]),double(p[7])} : Vec3{};
        int first=resolveActor(p[0]),second=resolveActor(p[1]);
        if (first<0 || second<0) {event_first=event_second=-1;return !inside;}
        for (int a:members(first)) {
            if (objects[a].kind!=-2 && !actors[a].active) continue;
            for (int b:members(second)) {
                if (objects[b].kind!=-2 && !actors[b].active) continue;
                // 8009abc4..8009ac78. Docking leaves the centres apart.
                // Only the unshifted tug/container tests consume this signal.
                auto& driver=actors[a].steering;
                const int cargo=actors[b].steering.type;
                if(t.test<31 && driver.cargo_contact && steering::tug_type(driver.type) &&
                   (cargo==163 || cargo==249)) {
                    driver.cargo_contact=false;
                    event_first=inside?a:-1;event_second=inside?b:-1;
                    return inside;
                }
                auto d=flight_math::sub(actors[a].position,flight_math::add(actors[b].position,offset));
                if (std::abs(d.x)<=p[2] && std::abs(d.y)<=p[3] && std::abs(d.z)<=p[4]) {
                    event_first=inside?a:-1;event_second=inside?b:-1;
                    return inside;
                }
            }
        }
        event_first=event_second=-1;
        return !inside;
    }
    case 8: return false;
    case 11: case 12: {
        // PAL campaigns skip both tests. Custom sight uses the same static
        // collision mesh as flight, independent of camera or draw distance.
        if(custom_required<0 || !world_ || !world_->retail)return false;
        const auto region=[&](Vec3 at) {
            if(world_->space)return int(world_->retail->orbital_region(flight_math::fixed(at)));
            for(std::size_t i=0;i<world_->dome_domains.size();++i) {
                const auto& d=world_->dome_domains[i];
                if(at.x>=d.min.x && at.x<=d.max.x && at.z>=d.min.z && at.z<=d.max.z)return int(i);
            }
            return -1;
        };
        bool live_pair=false;
        event_first=event_second=-1;
        for(int a:members(p[0]))for(int b:members(p[1])) {
            if(!actors[a].active || !actors[b].active)continue;
            live_pair=true;
            const auto from=actors[a].position,to=actors[b].position;
            const int r=region(from);
            if(r>=0 && r==region(to) && flight_math::retail_projectile_world(
                    *world_,from,flight_math::sub(to,from),1040,0,nullptr,r)>=1) {
                if(t.test==12)return false;
                event_first=a;event_second=b;
                return true;
            }
        }
        return live_pair && t.test==12;
    }
    case 9: case 23: return false; // Dispatched by attacked() at the reporting callback.
    case 17: return flag(p[0]);
    case 18: return !flag(p[0]);
    case 7: case 13: case 14: case 15: case 26: case 28: return false; // Delivered by contact, dependent event or player command.
    case 25:
        // Delivered specifically by GP3DGR 800ba974 to MAING 800a0d44; it has no polling predicate.
        return false;

    case 24: // NotExistsSideAll scans active actor records, ignoring points and groups.
        event_first=event_second=-1;
        return std::none_of(actors.begin(),actors.end(),[&](const MissionActor& a) {
            return objects[a.id].kind>=0 && a.active && a.side==p[0];
        });
    case 27:
        event_first=event_second=-1;
        return (p[0]==0 ? enemy_kills : civilian_kills)>=std::uint32_t(p[1]);
    case 39:
        event_first=event_second=-1;
        return std::uint32_t(barossa_shield)<=std::uint32_t(p[0]);
    case 40: {
        const int group=resolveActor(p[0]),ref=resolveActor(p[1]);
        if(group<0 || objects[group].kind!=-1 || ref<0 ||
           (!actors[ref].active && objects[ref].kind!=-2)) return false;
        int best=0x07000000;
        int chosen=-1;
        for(int i:members(group)) {
            if(!actors[i].active) continue;
            const auto delta=flight_math::fixed(flight_math::sub(actors[ref].position,actors[i].position));
            if((p[2] || p[3] || p[4]) &&
               (std::abs(delta[0])>=180000 || std::abs(delta[1])>=96000 || delta[2]<=0)) continue;
            const auto distance=steering::distance(delta);
            if(distance<best) {best=distance;chosen=i;}
        }
        if(chosen<0)return false;
        event_first=chosen;event_second=ref;return true;
    }
    case 33: case 34: {
        const int ref=resolveActor(p[0]);
        if(ref<0)return false;
        const auto& object=objects[ref];
        const auto& ids=object.members;
        const bool group=object.kind==-1 || object.kind==-5;
        if(object.kind==-5 && ids.empty()) {
            event_first=event_second=-1;
            return t.test==34; // Empty dynamic team, PAL 8009bb18.
        }
        for(int i:ids) {
            const bool in_game=objects[i].kind>=0 && actors[i].active && !(objects[i].flags&16) && !actors[i].mission_wreck;
            const bool match=(t.test==33)==in_game;
            if((!group || !p[1]) && match) {event_first=i;event_second=-1;return true;}
            if((!group || p[1]) && !match)return false;
        }
        event_first=event_second=-1;
        return p[1]==1;
    }
    case 29: case 30: {
        bool found=false;
        for (int i:members(p[0])) {
            if (!actors[i].active) continue;
            bool pass=t.test==29 ? actors[i].hull>=p[1] : actors[i].hull<p[1];
            if (p[2]==0 && pass) {event_first=i;event_second=-1;return true;}
            if (p[2]==1 && !pass) return false;
            found=true;
        }
        return p[2]==1 && found;
    }

    case 16: case 20: case 21: case 22: {
        const bool dome=t.test==21 || t.test==22;
        // A script can be constructed with pilot tables before the city
        // districts are available. Neither entry nor exit is known yet.
        if(dome && urbanTests() && std::size_t(p[1])>=world_->dome_domains.size())return false;
        const auto& ids=members(p[0]);
        const int selector=p[dome?2:1];
        for(int i:ids) {
            const auto& a=actors[i];
            if (!a.active && t.test!=16) continue;
            bool pass=a.active;
            if (t.test==20) pass=(objects[i].flags&16)!=0;
            if(dome) {
                if (!world_) continue;
                pass=world_->space;
                if (!pass) {
                    auto box=world_->dome_domains.at(p[1]);
                    if(custom_required<0)box=loaded_region(box);
                    pass=a.position.x>=box.min.x && a.position.x<=box.max.x &&
                         a.position.z>=box.min.z && a.position.z<=box.max.z;
                }
                if (t.test==22) pass=!pass;
            }
            if (!selector && pass) {event_first=i;event_second=-1;return true;}
            if (selector && !pass) return false;
        }
        if(t.test==20 || (t.test==16 && custom_required<0) || (dome && urbanTests()))
            event_first=event_second=-1;
        return selector==1;
    }

    case 6: case 10: case 19: {
        const auto& group=members(p[0]);
        auto satisfied=[&](int i) {
            switch(t.test) {
            case 6: return actors[i].identified;
            case 10: return actors[i].destroyed;
            default: return !actors[i].active;
            }
        };
        // MAING 8009e0b8, 8009e234..8009e24c. Inactive Any supplies
        // the first matching actor to the entire action list. All has
        // no subject. Neither inherits operands from a previous event.
        const bool inactive=t.test==19 && custom_required<0;
        if(inactive)event_first=event_second=-1;
        if(p[1])return std::all_of(group.begin(),group.end(),satisfied);
        const auto found=std::find_if(group.begin(),group.end(),satisfied);
        if(found==group.end())return false;
        if(inactive)event_first=*found;
        return true;
    }
    default: throw std::logic_error("Untranslated PAL condition " + std::to_string(t.test));
    }
}

bool Scenario::pilot_orders(const MissionActor& a) const {
    return !cinematic && pilot_body(a);
}

// A movie pilot keeps the same city damage callback even when the
// script owns its orders. Leave player and custom controllers alone.
bool Scenario::pilot_body(const MissionActor& a) const {
    return custom_required<0 && a.id!=player_id && (a.actor_class==1 || a.actor_class==3)
        && steering_tables_ && world_ && world_->retail;
}

// A passing fighter owns only its own movement draws. Its shot keeps
// the normal background combat and transport controllers active.
bool Scenario::movie_ground_combat() const {
    return cinematic && custom_required<0 && (!shot_ || shot_->cast==Cast::pass) && world_ && world_->retail &&
        !world_->space && steering_tables_;
}

// A transport already rolling at the cut keeps the same pilot through
// its last deadline. A timed exchange that includes the transport
// itself also needs the ordinary hit, roll and removal callbacks.
bool Scenario::movie_transport(const MissionActor& a) const {
    return cinematic && pilot_body(a) && !world_->space && aircraft_role(a,player_id)==14 &&
        !a.ship_section() && a.sinking.owner<0 &&
        (!shot_ || shot_->cast==Cast::pass ||
         (cast_combat() && shot_->flight && shot_->flight->window(a.id)) ||
         (a.lethal_stage && !a.lethal_in_cast && a.lethal_clock<shot_start_));
}

void Scenario::issue_order(MissionActor& a) {
    if(a.actor_class==4 && a.steering.command==1)a.steering.command=-1;
    ++a.order_generation;
    if(!pilot_orders(a))return;
    if(a.order==0)a.orders.post(AircraftOrders::idle);
    else if(a.order==35)a.orders.post(AircraftOrders::cargo);
    else if(a.order==55)a.orders.post(AircraftOrders::offset);
    else a.orders.post_action(a.order);
}

void Scenario::action(const Action& action,const Trigger* source) {
    const auto& p=action.args;
    auto start_aircraft=[&](MissionActor& a) {
        const int depth=world_ && world_->drawable_residue?world_->drawable_residue->actor(
            a.actor_class,a.model,a.hierarchy,a.shape_tree,a.steering.placed_flags,
            a.id==player_id,a.special_effects,a.scripted_asteroid()):0;
        if(a.id==player_id || (a.actor_class!=1 && a.actor_class!=3))return;
        auto& c=a.steering;
        const bool space=world_ && world_->space;
        if(space && a.scripted_asteroid()) {
            a.drawable_scale=(c.type==263?620:220)+(steering::next_random(steering_random_)&31);
            a.asteroid_tint=Asteroids::scripted_tint(steering::next_random(steering_random_));
            const int extent=a.drawable_scale*(a.model==4372?208:a.model==4370?266:0);
            a.max_hull=a.shield_reference=a.max_epp_resistance=extent/4;
            a.restore_hull();
            a.radius=extent;
            a.collision_half={double(extent),double(extent),double(extent)};
        }
        // 800711dc samples the initial hull on every appearance.
        a.evasion={a.evasion.threshold,a.hull};
        if(a.ship_section()) {
            ship_sections_[c.type-233]=a.id;
            c.section_clock=c.previous_section_clock=-1;
        }
        if(pilot_orders(a)) {
            // Appear starts a fresh pilot, even if a loss listener reuses
            // the script ID. Only orders after Appear reach this controller.
            a.orders={};
            if(!space)aggressors.erase(a.id);
            a.order=0;a.target=a.defender_leader=-1;a.epp_attack=false;
            c.crash.active=false;
            c.state=(c.placed_flags&1)?1:0;
            c.gate_course=false;c.gate_return_state=0;
            c.team_formation_generation=0;c.settled=false;
            c.reference=c.chosen=-1;
        }
        a.watched_gate=-1;
        c.active=false;c.activation_clock=action_clock_.value_or(source_clock());
        c.last_clock=c.activation_clock;
        // 80071228 initializes byte+1c6 to(random&31)+5 before the separate
        // scheduling draw. That byte has no recovered reader, but its draw
        // still advances the shared scene stream in actual Appear order.
        auto& random=cast_arrival(c.activation_clock)?movement_random(c.activation_clock):steering_random_;
        steering::next_random(random);
        if(space && a.scripted_asteroid() && c.type==238)
            c.initial.cruise=c.initial.maximum=1000+steering::next_random(steering_random_)%200;
        c.next_callback=c.activation_clock+steering::aircraft_initial_delay(space,space?100:50,
            steering::next_random(random));
        // MAING80071848 builds the attached asteroid rotation descriptor.
        if(space && a.scripted_asteroid()) {
            a.asteroid_pose.reset();
            a.asteroid_angle_clock=c.activation_clock;
            for(auto& angle:a.asteroid_angles)angle=steering::next_random(steering_random_);
            a.asteroid_spin[0]=(2000+steering::next_random(steering_random_)%4000)/1024;
            a.asteroid_spin[1]=(2000+steering::next_random(steering_random_)%4000)/1024;
        }
        c.schedule_order=++turret_schedule_order_;
        c.visible_depth=depth;c.parked=(c.placed_flags&1)!=0;c.command=-1;
        c.landing_pad_active=false;
        if(c.parked)reserveLandingPad(a,flight_math::fixed(a.position));
    };
    switch(action.code) {
    case 0: activate(p[0]); return;
    case 1: {
        // MAING 8009c62c leaves already completed events at -1. Later
        // All/Any tests can still see that those events took place.
        auto& event=triggers.at(p[0]);
        event.armed=false;
        if(&event!=source)event.executing=false;
        return;
    }
    case 49: orderTeamDefend(resolveActor(p[0]),resolveActor(p[1])); return;
    case 2: case 3: case 4: case 8: case 22: case 30: case 35: case 48:
        if(action.code==2 || action.code==4) {
            const int subject=resolveActor(p[0]);
            if(subject<0)return;
            if(objects[subject].kind==-5) {
                orderTeamDefend(subject,resolveActor(p[1]),action.code);return;
            }
        }
        if(action.code==3 && resolveActor(p[1])==player_id) {
            const int follower=resolveActor(p[0]);
            wingmen=follower>=0 && (objects[follower].kind<0 || actors[follower].active) ? follower : -1;
        }
        for(int id:members(p[0])) {
            auto& a=actors[id];
            if(a.actor_class==4 && (action.code==22 || action.code==30)) {
                // MAING preserves the combat order while changing the separate
                // ground movement target (MOB+76, pending bits 0x80/0x40).
                a.ground_mode=action.code;a.ground_target=resolveActor(p[1]);++a.ground_generation;
                a.ground_command_clock=action_clock_.value_or(source_clock());
                continue;
            }
            if(a.actor_class==4 && a.ground_mode==3){a.ground_mode=0;a.steering.road.unhandled=false;}
            a.target=resolveActor(p[1]); a.order=action.code; a.epp_attack=false; issue_order(a);
            if(action.code==2 && a.side>0) {
                for(int other:members(p[1]))
                    if(actors[other].side==0) a.hostile=true;
            }
        }
        return;
    case 5:
        for(int id:members(p[0])) {
            auto& a=actors[id]; if(a.active) continue;
            a.arn_collision=true;
            a.steering.placed_flags=a.spawn_flags;
            a.steering.spawn_yaw=a.steering.initial.yaw=std::int16_t(a.spawn_yaw);
            a.yaw=std::int16_t(a.spawn_yaw)*tau/65536;
            a.sinking={};
            a.position=a.spawn; a.active=true; a.destroyed=false; a.death_until=0;a.lethal_stage=a.lethal_clock=0; a.restore_hull();
            a.disabled=false;a.mission_wreck=false;a.presentation_model=0;
            if(a.actor_class==5) {
                a.steering.active=false;
                a.steering.command=-1;
                a.steering.visible=false;
                a.ground_turret={};
                initialize_ground_turrets(a,action_clock_.value_or(source_clock()));
            }
            //800b6f5c constructs nested children before its falling-spawn draw.
            if(a.actor_class==4 && a.steering.type==133) {
                a.opportunistic_target=-1;
                a.paired_turret={};a.paired_turret.pitch=-15000;a.paired_turret.burst=1;a.paired_turret.search_delay=0;
                a.last_turret_clock=action_clock_.value_or(source_clock());
                a.next_turret_clock=a.last_turret_clock+1025+steering::next_random(steering_random_)%570;
                a.turret_initialized=true;
            }
            if(a.actor_class==4) {
                a.steering.command=-1;
                a.ground_turret={};
                initialize_ground_turrets(a,action_clock_.value_or(source_clock()));
                a.ground_spawn_ready=false;a.ground_motion_active=false;
                a.ground_spawn_clock=action_clock_.value_or(source_clock());
                start_ground(a,a.ground_spawn_clock);
            }
            if(a.actor_class==5 && world_ && !world_->space && world_->retail && steering_tables_ &&
               !(placed_turret_rows.at(placed_turret_row(a.steering.type)).flags&0x80)) {
                // MAING 800ad9d4..adb1c: ordinary placed turrets anchor their
                // SHP lower edge to terrain. Row3 alone has the skip bit0x80.
                const auto clearance=steering_tables_->road_clearance.find(a.model);
                if(clearance!=steering_tables_->road_clearance.end()) {
                    auto position=flight_math::fixed(a.spawn),raw=position;
                    for(auto& v:raw)v=std::int32_t(std::uint32_t(v)*256);
                    int region=0;
                    for(std::size_t i=0;i<world_->dome_domains.size();++i) {
                        const auto& d=world_->dome_domains[i];
                        if(position[0]>=d.min.x+131072 && position[0]<=d.max.x-131072 &&
                           position[2]>=d.min.z+131072 && position[2]<=d.max.z-131072) {region=int(i);break;}
                    }
                    const auto ground=world_->retail->sweep(region,raw,{0,-256,0},0x400000,{8192,8192,8192},true);
                    a.position.y=steering::placed_turret_height(position[1],clearance->second,
                        ground.tick==CollisionHit::miss?-1:ground.tick);
                }
            }
            start_aircraft(a);
            if(a.actor_class==4 && (a.model==3933 || a.model==3942)) {
                a.infantry={};a.ground_motion_active=false;a.steering.active=false;
            }
            if(a.actor_class==12)camera_motion[id].start(flight_math::fixed(a.position),
                action_clock_.value_or(source_clock()),world_ && world_->space?relative_motion:steering::Vector{});
            if(a.actor_class==15 && a.model==2927) {
                a.npc_raptor={};a.npc_raptor_navigation={};a.steering.active=false;
                a.steering.activation_clock=action_clock_.value_or(source_clock());
                a.steering.next_callback=a.steering.activation_clock+
                    raptor_initial_delay(steering::next_random(steering_random_));
                if(movie_ground_combat())a.steering.schedule_order=++turret_schedule_order_;
            }
            if(a.actor_class==16)objects[id].flags|=16;
            else objects[id].flags&=~16;
            a.velocity={}; a.identified=false; a.target_classified=false;
            if((a.actor_class==0 || (custom_required>=0 && a.actor_class==14)) && id!=player_id && !cinematic) {
                if(custom_required>=0 && player_transfer>=0 && player_transfer!=id)
                    throw std::runtime_error("Two custom vehicle transfers fired in the same frame");
                switch(a.model) {case 3038: case 3365: case 782: case 3483: case 953: player_transfer=id; break; default: break;}
            }
            if(!cinematic && (id==player_id || id==player_transfer) &&
               player_vehicle(a.model)==PlayerVehicle::rhino) {
                a.ground_turret={};
                initialize_ground_turrets(a,action_clock_.value_or(source_clock()));
            }
            if(player_transfer!=id)registerTarget(a);
            actorConditionChanged(33,id);
        }
        return;
    case 6: case 7:
        for(int id:members(p[0])) {
            auto& a=actors[id];
            if(!a.active) continue;
            if(world_ && world_->drawable_residue) {
                if(a.actor_class==12)world_->drawable_residue->seal_heap();
                else world_->drawable_residue->invalidate();
            }
            // 8009cb70 may resend Kill from inside the first loss event.
            // The live pilot queue owns the repeated command. A movie
            // still clears the other sections on its explicit group Kill.
            if(action.code==7 && a.sinking.owner>=0 &&
               (a.steering.type-233==a.sinking.owner || (!cinematic && a.sinking.state==21)))continue;
            if(action.code==7 && world_ && world_->space && a.scripted_asteroid() && !pilot_orders(a)) {
                a.lethal_stage=1;
                continue;
            }
            if(pilot_orders(a)) {
                if(action.code==7) {
                    // 8009cb70 posts command 1. A later action may replace
                    // it before the pilot wakes, without losing registration.
                    a.orders.post_action(7);
                    continue;
                }
                a.orders.pending=false;
            }
            if(timedPlacement(a)) {
                if(action.code==7) {
                    applyPlacement(a,PlacementAction::kill);
                    continue;
                }
                applyPlacement(a,PlacementAction::disappear);
            }
            // 8009cb70 posts Kill. Leave both the target and the collider
            // registered until 800ae408 runs or a contact takes it below zero.
            if(action.code==7 && a.actor_class==5 && custom_required<0 && world_ &&
               world_->retail && steering_tables_ && !a.disabled && a.ground_turret[0].initialized) {
                const auto spec=placed_turret_spec(a.steering.type,a.hierarchy,a.shape_tree,steering_tables_);
                if(placed_turret_supported(spec.row) && spec.hierarchy) {
                    if(a.steering.command!=1) {
                        a.steering.command=1;
                        a.lethal_clock=int(action_clock_.value_or(source_clock()));
                    }
                    continue;
                }
            }
            // 8009cb70 posts Kill to the vehicle. A new combat order can
            // replace it before the next driver turn. Movement is separate.
            if(action.code==7 && source && movie_ground_combat() && a.actor_class==4 &&
               a.ground_motion_active && a.ground_start_phase>0 && !a.disabled &&
               a.ground_turret[0].initialized) {
                if(a.steering.command!=1) {
                    a.steering.command=1;
                    a.lethal_clock=int(action_clock_.value_or(source_clock()));
                }
                continue;
            }
            if(action.code==7) { a.destroyed=true; removePlaced(a,true); }
            if(a.actor_class==12) {
                // Moving cameras are actors. A later MoveAppear constructs
                // a fresh one even when it reuses the same placement.
                a.order=0;a.target=-1;
                camera_arrived[id]=false;camera_speed[id]=0;
                camera_motion[id]={};
            }
            a.active=false;
            unregisterTarget(id);
            actorConditionChanged(34,id);
            if(action.code==6)actorConditionChanged(19,id);
            // Action 7 posts a Kill order (8009cb70, 800a2c1c). Other
            // actions in this list can still cancel the subscription.
            if(action.code==7 && custom_required<0)pending_destructions_.push_back(id);
            actorConditionChanged(24,id);
            if(action.code==6 && pilot_orders(a) && !world_->space)aggressors.erase(id);
        }
        return;
    case 9: case 57: {
        if(world_ && world_->drawable_residue)world_->drawable_residue->message();
        auto m=radio.at(p[0]); m.training=action.code==57;
        messages.push_back(std::move(m));
        return;
    }
    case 11:
        // 8009ce60 ignores FailObjective once success is pending (800b56f8)
        // or end state 4 has begun (800b5ab4 & 0x80).
        if(success_request_clock>=0)return;
        objective.at(p[0])=ObjectiveState::failed;
        if(!cinematic && p[0]<16 && failure_scene_clock<0) {
            failure_request_clock=action_clock_.value_or(source_clock());
            discard_radio_before=messages.size();
        }
        return;
    case 10:
        objective.at(p[0])=ObjectiveState::complete;
        if(custom_required<=0)return;
        [[fallthrough]];
    case 12:
        if(custom_required>=0) {
            if(failure_request_clock>=0 || failure_scene_clock>=0)return;
            for(int i=0;i<16;++i)
                if((custom_required & (1<<i)) && objective.at(i)!=ObjectiveState::complete)return;
        }
        if(cinematic) {
            if(cinematic_end_clock<0)cinematic_end_clock=action_clock_.value_or(source_clock());
        } else if(success_request_clock<0) {
            // 8009cfb8 records the request clock and discards queued radio;
            // messages queued later in this action list still play.
            success_request_clock=action_clock_.value_or(source_clock());
            success_pending_=true;
            discard_radio_before=messages.size();
        }
        return;
    case 13:
        for(int id:members(p[0])) {
            auto& a=actors[id];
            if(pilot_orders(a)) {
                a.orders.post_action(13);
                continue;
            }
            a.order=13; a.target=-1; a.epp_attack=false; ++a.order_generation;
        }
        return;
    case 15: case 16: writeFlag(p[0],action.code==15); return;
    case 17: case 18: case 19: {
        auto id=p[0];
        if (!triggers.at(id).armed || triggers[id].test!=13) return;
        if (action.code==17) ++counts[id];
        else if (action.code==19) counts[id]=p[1];
        else if (--counts[id]==0) fire(id);
        return;
    }
    case 47:
        mission_variables.at(p[1]-1)=resolveActor(p[0]);
        return;
    case 50: ground_team_group=resolveActor(p[0]); return;
    case 51:
        for(int id:members(p[0])) {
            auto& a=actors[id];
            a.order=2; a.target=resolveActor(p[1]); issue_order(a);
            a.epp_attack=a.active || objects[resolveActor(p[0])].kind!=-1;
        }
        return;
    case 54: {
        // All three authored Teleport calls recreate a live aircraft at a waypoint.
        const int dest=resolveActor(p[1]),id=resolveActor(p[0]);
        if(id<0 || dest<0 || !actors[id].active) return;
        auto& a=actors[id];
        const auto& at=actors[dest];
        a.position=a.spawn=at.spawn;
        if(objects[dest].kind!=-2) a.spawn_yaw=at.spawn_yaw;
        a.yaw=a.spawn_yaw*tau/65536;
        a.hull=std::min(a.hull,a.max_hull);
        a.epp_resistance=a.max_epp_resistance;
        a.disabled=false;
        objects[id].flags&=~16;
        aggressors.erase(id);
        a.target=-1; a.order=0; issue_order(a);
        a.identified=false; a.target_classified=false; a.epp_attack=false; a.velocity={}; a.guns={}; a.duel={};
        a.steering.active=false; a.steering.road={}; a.steering.chosen=-1;
        a.steering.placed_flags=objects[dest].kind==-2 ? objects[dest].flags&255 : at.steering.placed_flags;
        a.spawn_flags=a.steering.placed_flags;
        a.arn_collision=true;
        a.steering.parked=(a.steering.placed_flags&1)!=0;
        a.steering.spawn_yaw=a.steering.initial.yaw=static_cast<std::int16_t>(a.spawn_yaw);
        return;
    }
    case 59: {
        const int source=resolveActor(p[1]);
        if(source<0) return;
        // MAING 8009fc08 calls the read/write pair separately for each group member.
        const auto& donor=actors[source];
        for(int id:members(p[0])) {
            int percent=donor.shield_reference ? donor.hull*100/donor.shield_reference : 1;
            actors[id].hull=actors[id].hull*percent/100;
        }
        return;
    }
    case 20: {
        special_mode=p[0];
        const auto now=action_clock_.value_or(source_clock());
        switch(special_mode) {
        case 1: lap_mode=1; break;
        case 2: lap_mode=2; lap_start=now; break;
        case 3:
            lap_mode=1;last_lap=now-lap_start;
            if(!best_lap || last_lap<best_lap)best_lap=last_lap;
            // MAING 8009d16c also resets the origin on a slower lap.
            lap_start=now;
            break;
        case 4: timed_mission=true;timed_start=now;break;
        case 5: special_five=true;break;
        }
        return;
    }
    case 23: case 24: case 25: case 26:
        if (world_ && world_->space && action.code==23) {
            orbital_asteroids={p[0],p[1]};
            if(world_->spawn_asteroids)world_->spawn_asteroids(p[0],relative_motion,steering_random_);
        }
        else if(world_ && world_->retail)
            world_->retail->set_gates(action.code<25?p[0]:-1,action.code<25?p[1]:-1,
                                      action.code==23 || action.code==25);
        return;
    case 21:
        for(int id:members(p[0])) {
            auto& a=actors[id];
            a.target=-1;a.order=0;a.epp_attack=false;issue_order(a);
            if(!a.steering.road.active)a.velocity={};
        }
        return;
    case 27:
        for(int id:members(p[0])) if(actors[id].active) actors[id].hull=std::min(actors[id].hull,p[1]);
        return;
    case 28: {
        int destination=resolveActor(p[1]);
        if(destination<0) return;
        // MoveAppear flag 6 temporarily assigns the other placement's XYZ
        // while constructing the actor; the original placement survives reuse.
        const auto& group=members(destination);
        if(group.empty()) return;
        const auto at=actors[group.front()].spawn;
        for (int id:members(p[0])) {
            auto& actor=actors[id];
            if(actor.active) continue;
            actor.sinking={};
            actor.position=at; actor.active=true; actor.destroyed=false;actor.death_until=0;actor.lethal_stage=actor.lethal_clock=0;
            actor.restore_hull();actor.velocity={};actor.identified=false;actor.target_classified=false;
            actor.disabled=false;
            if(pilot_orders(actor)) {
                // MoveAppear borrows the origin's parked bit for this
                // activation. Leave the pilot's own spawn flags intact.
                const int origin=group.front();
                const int flags=objects[origin].kind==-2?objects[origin].flags:objects[origin].placement_flags;
                actor.steering.placed_flags=(actor.spawn_flags&~1)|(flags&1);
            }
            start_aircraft(actor);
            if(actor.actor_class==12)camera_motion[id].start(flight_math::fixed(actor.position),
                action_clock_.value_or(source_clock()),world_ && world_->space?relative_motion:steering::Vector{});
            objects[id].flags&=~16;
            actor.yaw=actor.spawn_yaw*tau/65536;
            registerTarget(actor);
        }
        return;
    }
    case 29: {
        // 8009d644: only the containing Proximity or ProximityOffset event
        // supplies a dock. An ActivateEvent call starts a new event context.
        std::optional<Vec3> dock;
        if(source && (source->test==4 || source->test==31)) {
            const int target=resolveActor(source->args[1]);
            if(target>=0 && (objects[target].kind==-2 || (objects[target].kind>=0 && actors[target].active))) {
                dock=actors[target].position;
                if(source->test==31)
                    *dock=flight_math::add(*dock,{double(source->args[5]),double(source->args[6]),double(source->args[7])});
                for(auto& berth:berths)
                    if(berth.point.x==dock->x && berth.point.y==dock->y && berth.point.z==dock->z)
                        berth.visited=true;
                dock->y+=4000;
                auto& player=actors[player_id];
                player.hull=std::min(player.max_hull,player.hull+player.max_hull/2+1);
                player.position=*dock;
            }
        }
        pending_rearms.push_back({p,dock});
        return;
    }
    case 31: mood=p[0]; return;
    case 14: case 37: return; // Wreck and ChangeCamView share MAING's next-action branch.
    case 33: return; // ChangeLight skips space. Its urban service 800ed830 returns immediately.
    case 32:
        for(int id:members(p[0])) {
            auto& actor=actors[id];
            actor.order=32;
            actor.attack_side_selector=p[1];
            actor.target=-1;
            actor.epp_attack=false;
            ++actor.order_generation;
        }
        return;
    case 36: {
        // MAING 800a22b4 visits active craft of the requested side in MOB order.
        if(!actors[player_id].active) return;
        const int threat=resolveActor(p[0]);
        for(auto& actor:actors) {
            const int cls=actor.actor_class;
            if(!actor.active || !(cls==1 || cls==3 || cls==4 || cls==15)) continue;
            if(p[1]!=-1 && actor.side!=(p[1]&3)) continue;
            actor.order=8;
            actor.target=threat;
            actor.epp_attack=false;
            issue_order(actor);
        }
        return;
    }
    case 34:
        for(auto& event:triggers) event.armed=false;
        return;
    case 38: if(objective.at(p[0])==ObjectiveState::hidden) objective[p[0]]=ObjectiveState::active; return;
    case 39:
        for(int target:members(p[1])) if(actors[target].active)
            for(int source:members(p[0])) if(source!=target && actors[source].active &&
                actors[source].side!=actors[target].side) {
                addAggressor(target,source);
                if(objects[target].team>=0) addAggressor(objects[target].team,source);
                if(source==player_id) actors[target].hostile=true;
            }
        return;
    case 40:
        for(int id:members(p[0])) actors[id].identified=true;
        return;
    case 41: case 42: {
        int team=resolveActor(p[0]);
        if (team<0) return;
        const auto affected=members(p[1]);
        for (int id:affected) if (actors[id].active) updateTeam(team,id,action.code==41);
        return;
    }
    case 43:
        for(int id:members(p[0])) {
            // An idle camera can have a callback earlier in the same
            // field as a kill or a timer. It had no new order then.
            // Keep ties for the new move, as in the normal camera pass.
            auto& motion=camera_motion[id];
            const int issued=action_clock_.value_or(source_clock());
            if(motion.initialized && motion.stopped && motion.next<issued)
                motion.next+=500*((issued-motion.next+499)/500);
            actors[id].order=43;actors[id].target=p[1];camera_arrived[id]=false;camera_speed[id]=p[2];
            ++actors[id].order_generation;
        }
        return;
    case 44: case 56: {
        const int mode=action.code==56 ? 3 : p[2];
        if(action.code==56) view_offset={p[2],p[3],p[4]};
        if(mode==10) return; // Player-overlay handoff leaves the selected tracking camera intact.
        if(mode==0) {
            // A timed release can immediately start another tracking shot
            // from the same eye in this event chain. Keep the outgoing pair
            // for intermediate draws, without changing the live handoff.
            if(!cinematic && entry==Entry::none && view_mode) {
                previous_movie_eye_=viewpoint;
                previous_movie_target_=view_target;
                movie_target_clock_=action_clock_?int(*action_clock_):-1;
            }
            // The cockpit comes back under the retreating masks. A new
            // tracking shot in this event chain keeps them closed.
            if((entry==Entry::tracking && entry_letterbox_open<0) ||
               (!cinematic && entry==Entry::none && view_mode!=0))
                entry_letterbox_open=action_clock_.value_or(source_clock());
            returnPlayerView();return;
        }
        const int source=resolveActor(p[0]),target=live(p[1]);
        if(source<0 || target<0) return;
        if(!cinematic && entry==Entry::none)entry_letterbox_open=-1;
        if(has_steering_view_ && (viewpoint!=source || view_target!=target || view_mode!=mode))
            traffic_cut_=TrafficCut{action_clock_.value_or(source_clock()),steering_view_.eye,steering_view_.nose};
        if(cinematic && (viewpoint!=source || view_target!=target || view_mode!=mode)) {
            previous_movie_eye_=view_mode==mode?viewpoint:-1;
            previous_movie_target_=view_mode==mode?view_target:-1;
            movie_target_clock_=action_clock_?int(*action_clock_):-1;
        }
        viewpoint=source;view_target=target;view_mode=mode;
        return;
    }
    case 45: case 46:
        lighting_.command(action.code==46,{p[0],p[1],p[2]},p[3],action_clock_.value_or(source_clock()));
        return;
    case 58:
        relative_motion={p[0],p[1],p[2]};
        return;
    case 52: case 53: case 60: {
        // 8009e288 temporarily substitutes MOB placements during construction.
        const auto& origins=members(p[1]);
        const auto& recipients=members(p[0]);
        const int origin_ref=resolveActor(p[1]);
        if(origin_ref<0 || origins.empty())return;
        for(std::size_t i=0;i<recipients.size();++i) {
            const auto index=objects[origin_ref].kind==-1?i:0;
            if(index>=origins.size())continue;
            const int id=recipients[i],origin=origins[index];
            auto& actor=actors[id];
            const auto& anchor=actors[origin];
            const bool point=objects[origin].kind==-2;
            if(actor.active || objects[id].kind<0 || (!point && !anchor.active))continue;
            const auto original=actor.spawn;
            const auto original_yaw=actor.spawn_yaw;
            const auto original_flags=actor.spawn_flags;
            auto position=flight_math::fixed(anchor.position);
            // The placement uses the aircraft at the timed action, even
            // when the carrier's pilot is still due later on that tick.
            // A proximity scan has separate ordering with the pilot.
            if(action.code==53 && source && source->test==1 && cinematic && !point &&
               pilot_body(anchor) && !world_->space && action_clock_ && anchor.steering.active) {
                const auto& c=anchor.steering;
                auto low=c.fraction;
                position=c.position;
                steering::advance_position(position,low,c.motion.velocity,int(*action_clock_)-c.last_clock);
            }
            steering::Vector delta{p[2],p[3],p[4]};
            int yaw=point?actor.spawn_yaw:0;
            if(action.code==53) {
                yaw=std::int16_t(p[5]);
                if(!point) {
                    const int heading=int(std::lround(anchor.yaw*65536/tau));
                    const int cosine=steering_tables_?steering_tables_->cosine(heading):int(std::lround(std::cos(anchor.yaw)*16384));
                    const int sine=steering_tables_?steering_tables_->sine(heading):int(std::lround(std::sin(anchor.yaw)*16384));
                    auto product=[](int a,int b){return int((std::int64_t(a)*b)>>14);};
                    delta[0]=product(p[2],cosine)+product(p[4],sine);
                    delta[2]=product(p[2],-sine)+product(p[4],cosine);
                    yaw+=heading;
                }
            } else if(action.code==60) {
                // Flags 0x56/0x96 select exactly three draws, in X, Y, Z order.
                const bool narrow=p[5]!=0;
                auto offset=[&](int half,int gap) {
                    int value=half-int(steering::next_random(steering_random_)%(2*half));
                    if(gap)value+=value>0?gap:-gap;
                    return value*1000;
                };
                delta[0]+=narrow?offset(180,0):offset(1200,180);
                delta[1]+=narrow?offset(96,0):offset(600,96);
                delta[2]+=offset(1000,0);
            }
            for(int k=0;k<3;++k)position[k]+=delta[k];
            actor.spawn=flight_math::world_vec(position);
            actor.spawn_yaw=std::uint16_t(yaw);
            actor.spawn_flags=point?(objects[origin].flags&255):anchor.spawn_flags;
            this->action({5,{id}});
            actor.spawn=original;
            actor.spawn_yaw=original_yaw;
            // Class constructors retain their live state. Restore the placement
            // attributes when the next ordinary Appear constructs this actor.
            actor.spawn_flags=original_flags;
        }
        return;
    }
    case 55:
        for(int id:members(p[0])) {
            auto& a=actors[id];
            if(!a.active || (a.actor_class!=1 && a.actor_class!=3 && a.actor_class!=4))continue;
            a.move_offset={p[2],p[3],p[4]};
            a.target=resolveActor(p[1]);a.order=55;a.epp_attack=false;issue_order(a);
            if(a.ground_mode==3){a.ground_mode=0;a.steering.road.unhandled=false;}
        }
        return;
    case 61:
        barossa_shield=std::int32_t(std::uint32_t(barossa_shield)-std::uint32_t(p[0]));
        for(std::size_t i=0;i<triggers.size();++i) {
            const auto& t=triggers[i];
            if(t.armed && t.test==39 && barossa_shield<=t.args[0]) {
                event_first=event_second=-1;
                fire(int(i));
            }
        }
        return;
    case 62: case 63:
        for(int id:members(p[0])) {
            auto& actor=actors[id];
            if(actor.active && (actor.actor_class==1 || actor.actor_class==3))actor.arn_collision=action.code==63;
        }
        return;
    default: throw std::logic_error("Untranslated PAL action " + std::to_string(action.code));
    }
}

void Scenario::updateTeam(int team,int member,bool add) {
    auto& destination=objects.at(team);
    if(destination.kind!=-5) throw std::logic_error("Invalid PAL team operand");
    auto& object=objects.at(member);
    if (add) {
        if (object.team==team) return;
        if (object.team>=0) updateTeam(object.team,member,false);
        object.team=team;
        destination.members.insert(destination.members.begin(),member);
        // 8009963c and 8009977c merge after linking the pilot. The
        // personal list remains intact when leaving the formation.
        if(pilot_orders(actors[member]) && !world_->space) {
            const auto list=aggressors.find(member);
            if(list!=aggressors.end())steering::merge_threats(aggressors[team],list->second,
                [&](int id){return actors[id].active;});
        }
        // MAING 800a3fa8 selects the slowest eligible flight leader (CFT+0x48).
        const int previous=destination.leader;
        if (previous<0 || ((actors[previous].actor_class==1 || actors[previous].actor_class==3 ||
            actors[previous].actor_class==4) && speeds[previous]>speeds[member])) destination.leader=member;
    } else {
        if (object.team!=team) return;
        auto& list=destination.members;
        list.erase(std::remove(list.begin(),list.end(),member),list.end());
        object.team=-1;
        // 80099adc releases the shared list when the last pilot leaves.
        if(list.empty() && pilot_orders(actors[member]) && !world_->space)aggressors.erase(team);
        if (destination.leader==member) {
            destination.leader=-1;
            for(int id:list)
                if(destination.leader<0 || speeds[id]<speeds[destination.leader]) destination.leader=id;
        }
    }
}

void Scenario::addAggressor(int roster,int actor,std::optional<std::uint32_t> when) {
    auto& list=aggressors[roster];
    const auto now=when.value_or(action_clock_.value_or(source_clock()));
    auto replace=list.end();
    auto oldest=now;
    for(auto it=list.begin();it!=list.end();++it) {
        if(it->actor==actor || !actors[it->actor].active) {replace=it;break;}
        if(list.size()==10 && it->clock<=oldest) {oldest=it->clock;replace=it;}
    }
    if(replace!=list.end()) {
        // 800a1af0 moves only actor/time: accumulated priority belongs to
        // the recycled list node and survives replacement.
        replace->actor=list.front().actor;replace->clock=list.front().clock;
        list.front().actor=actor;list.front().clock=now;
    } else list.insert(list.begin(),{actor,now});
}

void Scenario::playerCommand(WeaponEffect command,int target) {
    if(target>=0 && (std::size_t(target)>=actors.size() || !actors[target].active)) return;
    if(command==WeaponEffect::wingman) {
        if(wingmen<0) return;
        for(int member:members(wingmen)) {
            auto& a=actors[member];
            if(!a.active || a.steering.crash.active) continue;
            a.target=target<0 ? player_id : target;
            a.order=target<0 ? 3 : 2; a.epp_attack=false;
            issue_order(a);
        }
        return;
    }
    if(command!=WeaponEffect::ground_team) return;
    // 800a10b0 snapshots which events were armed before invoking any nested actions.
    std::vector<int> armed;
    for(int i=0;i<int(triggers.size());++i)
        if(triggers[i].armed && triggers[i].test==28) armed.push_back(i);
    for(int i:armed) {
        if(!triggers[i].armed) continue;
        const int ref=resolveActor(triggers[i].args[0]);
        const auto& group=members(ref);
        if(ref<0 ? target>=0 : std::find(group.begin(),group.end(),target)==group.end()) continue;
        event_first=ground_team_group;event_second=target;fire(i);
    }
}

int Scenario::pilotRegion(const steering::Vector& p) const {
    // 80098c5c insets the loaded rectangle by a single cell per side.
    for(std::size_t i=0;i<world_->dome_domains.size();++i) {
        const auto d=loaded_region(world_->dome_domains[i]);
        if(p[0]>=d.min.x+131072 && p[0]<=d.max.x-131072 &&
           p[2]>=d.min.z+131072 && p[2]<=d.max.z-131072)return int(i);
    }
    return 0;
}
void Scenario::scriptGates(std::uint32_t when) {
    if(!world_ || !world_->retail)return;
    const auto& gates=world_->retail->gates;
    const auto position=flight_math::fixed(actors[player_id].position);
    auto player=[&](int next) {
        script_region_=next;
        regionChanged(when);
    };
    auto watched=[&](int index,const CollisionGate& gate) {
        // MAING 80099d44 prepends the new pending pilot to a gate's list.
        // A previously registered arrival can still notify on a closed gate.
        std::vector<std::pair<std::uint64_t,int>> arrivals;
        const int quadrant=((gate.yaw+8192)>>14)&3;
        for(const auto& a:actors) {
            if(a.watched_gate!=index || !a.active || !a.steering.active)continue;
            if(!in_city_gate(gate,a.steering.position))continue;
            const int direction=a.steering.orientation[(quadrant&1)?6:8];
            if(quadrant<2 ? direction<=0 : direction>=0)continue;
            arrivals.emplace_back(a.watch_order,a.id);
        }
        std::sort(arrivals.rbegin(),arrivals.rend());
        for(const auto& [order,id]:arrivals) {
            auto& a=actors[id];
            if(a.watched_gate!=index || a.watch_order!=order || !a.active)continue;
            // 8007f0b0 updates the collider before 80099068 notifies.
            a.watched_gate=-1;
            a.pilot_region=gate.destination;
            regionChanged(when);
        }
    };
    // GAMERAPT 8011d170 visits waiting pilots from an NPC Raptor
    // steering callback. It never changes the player's script region.
    if(steering_notices_) {
        for(int i=int(gates.size())-1;i>=0;--i)watched(i,gates[i]);
    } else walk_city_gates(gates,script_region_,position,player,watched);
}

void Scenario::regionChanged(std::uint32_t when) {
    if(!urbanTests())return;
    if(steering_notices_) {
        steering_notices_->push_back({-1,when,true});
        return;
    }
    // 800a135c visits all armed tests in script order, even when the
    // craft that crossed is different from the subject being watched.
    const auto previous=action_clock_;
    const int first=event_first,second=event_second;
    action_clock_=when;
    for(int i=0;i<int(triggers.size());++i) {
        const auto& t=triggers[i];
        if(t.armed && (t.test==21 || t.test==22) && matches(t))fire(i);
        event_first=first;event_second=second;
    }
    action_clock_=previous;
}

void Scenario::actorConditionChanged(unsigned code,int actor) {
    // MAING 800a08a4..800a0994 walks armed Destroyed subscriptions once
    // per loss. Even a group with a nonzero second operand matches the
    // member that was removed. GPed retains its authored Any/All predicate.
    if(code==10 || code==19) {
        if(custom_required>=0)return;
        if(code==10 && steering_notices_) {
            steering_notices_->push_back({actor,action_clock_});
            return;
        }
        const int first=event_first,second=event_second;
        for(int i=0;i<int(triggers.size());++i) {
            const auto& t=triggers[i];
            if(!t.armed)continue;
            if(code==10 && t.test==10) {
                const auto& ids=members(t.args[0]);
                if(std::find(ids.begin(),ids.end(),actor)==ids.end())continue;
                event_first=actor;event_second=-1;
                fire(i);
            } else if(t.test==19) {
                // A removal rechecks all Inactive groups in table order,
                // even on silent loss of a non-member. A failed predicate
                // can clear the subjects, so restore them on both paths.
                if(matches(t))fire(i);
            } else continue;
            event_first=first;event_second=second;
        }
        return;
    }
    // MAING 800a0f0c snapshots armed camera-arrival subscriptions before
    // dispatch. A sibling already armed can share this arrival; an event
    // armed by that sibling's actions must wait for the next one.
    if(code==26) {
        std::vector<int> waiting;
        for(int i=0;i<int(triggers.size());++i)
            if(triggers[i].armed && triggers[i].test==26)waiting.push_back(i);
        for(int i:waiting)if(triggers[i].armed && resolveActor(triggers[i].args[0])==actor) {
            event_first=actor;event_second=-1;fire(i);
        }
        return;
    }
    for(int i=0;i<int(triggers.size());++i) {
        const auto& t=triggers[i];
        if(!t.armed || t.test!=code)continue;
        if(code!=24) {
            const auto& ids=members(t.args[0]);
            if(std::find(ids.begin(),ids.end(),actor)==ids.end())continue;
        }
        if(!matches(t))continue;
        fire(i);
    }
}

void Scenario::movementComplete(int actor) {
    // MAING 800a0d44 is called at the OnRoad handoff, never polled by distance.
    for(int i=0;i<int(triggers.size());++i) {
        const auto& t=triggers[i];
        if(!t.armed || t.test!=25)continue;
        const auto& group=members(t.args[0]);
        if(std::find(group.begin(),group.end(),actor)==group.end())continue;
        event_first=actor;event_second=-1;fire(i);
    }
}
void Scenario::collide(int first,int second) {
    for (int i=0;i<static_cast<int>(triggers.size());++i) {
        const auto& t=triggers[i];
        if (!t.armed || t.test!=7) continue;
        const auto& a=members(t.args[0]);
        const auto& b=members(t.args[1]);
        if (std::find(a.begin(),a.end(),first)==a.end() || std::find(b.begin(),b.end(),second)==b.end()) continue;
        event_first=-1;event_second=-1;
        fire(i);
    }
}

void Scenario::registerTarget(const MissionActor& actor) {
    const int c=actor.actor_class;
    //800b6f54 excludes TRIPWIRE: global40830 is the loaded CFT252 slot.
    if(c==4 && actor.steering.type==252)return;
    if(actor.id!=player_id && c!=1 && c!=3 && c!=4 && c!=5 && c!=6 && c!=15 && c!=16)return;
    if(std::find(target_registry_.begin(),target_registry_.end(),actor.id)==target_registry_.end())
        target_registry_.insert(target_registry_.begin(),actor.id);
}
void Scenario::unregisterTarget(int id) {
    target_registry_.erase(std::remove(target_registry_.begin(),target_registry_.end(),id),target_registry_.end());
    // Original actor weak references are cleared on destruction. Reusing the
    // same script ID must not silently retarget an emplacement to its new body.
    for(auto& actor:actors)if(actor.actor_class==5)
        for(auto& turret:actor.ground_turret)if(turret.target==id)turret.target=-1;
}
void Scenario::synchronizeTargets() {
    // Public fixtures can directly change actors. Ordinary game construction
    // registers at the action itself, preserving within-field script order.
    auto previous=target_registry_;
    for(int id:previous)if(!actors[id].active)unregisterTarget(id);
    for(const auto& actor:actors)if(actor.active)registerTarget(actor);
}
bool Scenario::timedPlacement(const MissionActor& actor) const {
    return actor.actor_class==6 && custom_required<0 && world_ && world_->retail;
}

void Scenario::applyPlacement(MissionActor& actor,PlacementAction action,int amount) {
    // A pending class 6 controller remains registered and can receive
    // further hits and Kill commands. Only Disappear cancels its callback.
    const auto pending=std::find_if(pending_removals_.begin(),pending_removals_.end(),
        [&](const PendingRemoval& removal){return removal.actor==actor.id;});
    const bool scheduled=pending!=pending_removals_.end();
    if(action==PlacementAction::disappear) {
        if(scheduled)pending_removals_.erase(pending);
        return;
    }
    const bool scripted=action==PlacementAction::kill;
    const auto when=scripted?action_clock_.value_or(source_clock()):source_clock();
    const unsigned motion_seed=steering_random_;
    PlacementWindow state{actor.hull,scheduled?std::uint32_t(pending->due):0u};
    const int draws=state.apply(action,amount,when,[&]{steering::next_random(steering_random_);});
    actor.hull=state.hull;
    if(draws)queuePlacement(actor,scripted,scheduled?0:state.due,motion_seed);
}

void Scenario::unregisterActor(const MissionActor& actor) {
    // 80099978 detaches the old pilot before loss subscribers can issue
    // Appear or JoinTeam for the same script ID.
    const bool retiring=!actor.active && actor.destroyed && pilot_orders(actor);
    if(retiring && objects[actor.id].team>=0)
        updateTeam(objects[actor.id].team,actor.id,false);
    unregisterTarget(actor.id);
    if(!actor.active) {
        actorConditionChanged(34,actor.id);
        actorConditionChanged(actor.destroyed ? 10 : 19,actor.id);
        actorConditionChanged(24,actor.id);
    }
    // MOB +60 remains visible on entry to the loss event. The retiring
    // pilot also clears a list recreated by PutInAList after Appear.
    if(retiring && !world_->space)aggressors.erase(actor.id);
}

void Scenario::removePlaced(const MissionActor& actor,bool scripted) {
    if(actor.actor_class==5 && actor.destroyed && custom_required<0 && world_ && world_->retail) {
        const auto& spec=placed_turret_rows.at(placed_turret_row(actor.steering.type));
        // 800af1d4 consumes these draws before the first loss listener.
        // Use the previous drawable even for orbital guns that have since moved.
        turret_effects(spec.flags,true,actor.steering.visible,false,[&]{steering::next_random(steering_random_);});
    }
    unregisterActor(actor);
    if (actor.actor_class!=6 || !world_ || !world_->retail) return;
    const auto already=[&](const PendingRemoval& entry){return entry.actor==actor.id;};
    if (std::any_of(pending_removals_.begin(),pending_removals_.end(),already)) return;
    queuePlacement(actor,scripted,fields_*1040/50+800,std::nullopt);
}

void Scenario::queuePlacement(const MissionActor& actor,bool scripted,std::uint64_t due,
                              std::optional<unsigned> motion_seed) {
    int region=0;
    if (world_->space) region=world_->retail->orbital_region(flight_math::fixed(actor.position));
    else {
        // MAING 80098c5c returns the first inner city rectangle, defaulting to zero.
        const auto& at=actor.position;
        for(unsigned i=0;i<world_->dome_domains.size();++i) {
            const auto& d=world_->dome_domains[i];
            if(at.x>=d.min.x+131072 && at.x<=d.max.x-131072 &&
               at.z>=d.min.z+131072 && at.z<=d.max.z-131072) {region=int(i);break;}
        }
    }
    PlacedBlast blast{actor.model,actor.hierarchy,region,int(std::lround(actor.yaw*65536/tau)),actor.steering.placed_flags,
                      actor.position,actor.collision_half,scripted?PlacedBlast::scripted:PlacedBlast::damage,motion_seed};
    if(!scripted || actor.model!=1540)placed_blasts_.push_back(blast);
    if(!due)return;
    blast.stage=PlacedBlast::removal;
    // A timer can deliver a script clock earlier than the current field.
    // Keep equal deadlines in insertion order.
    const auto before=std::upper_bound(pending_removals_.begin(),pending_removals_.end(),due,
        [](auto when,const PendingRemoval& entry){return when<entry.due;});
    pending_removals_.insert(before,{actor.id,blast,due});
}
void Scenario::updatePlaced() {
    std::uint64_t ticks=fields_*1040/50;
    while (!pending_removals_.empty() && pending_removals_.front().due<=ticks) {
        // Listeners may destroy or recreate other objects and mutate this queue.
        const auto entry=pending_removals_.front();
        pending_removals_.erase(pending_removals_.begin());
        auto& a=actors[entry.actor];
        if(timedPlacement(a) && a.active) {
            const auto previous=action_clock_;
            action_clock_=unsigned(entry.due);
            a.active=false;
            a.destroyed=true;
            a.hull=0;
            unregisterActor(a);
            if(!a.active && objects[a.id].team>=0)updateTeam(objects[a.id].team,a.id,false);
            action_clock_=previous;
        }
        const auto& blast=entry.blast;
        const auto pos=flight_math::fixed(blast.origin);
        if(a.medium_placement && blast.model!=5518 && steering_tables_ && !world_->space) {
            // 800e11b4 calls 800e1654 before registering the collision key.
            // It uses the SHP extents without the class-6 contact margin.
            steering_tables_->roads.remove_upper(*world_->retail,blast.region,blast.model,pos,
                int(blast.half.x-placed_margin),int(blast.half.z-placed_margin));
        }
        if(world_->retail->set_replacement(blast.region,blast.model,blast.replacement,pos) && blast.replacement)
            placed_replacements[{blast.region,pos[0]>>7,pos[2]>>7}]=blast.replacement;
        if(blast.model!=1540)placed_blasts_.push_back(blast);
    }
}
void Scenario::playerKill(int counter) {
    auto& value=counter==0 ? enemy_kills : civilian_kills;
    ++value;
    for(int i=0;i<int(triggers.size());++i) {
        const auto& t=triggers[i];
        if(t.armed && t.test==27 && t.args[0]==counter && value>=std::uint32_t(t.args[1])) {
            event_first=event_second=-1;fire(i);
        }
    }
}
// MAING 800a150c also runs before any hit, when an ordered attacker
// enters range. The event operands are the ordered source and victim.
void Scenario::attacked(int source,int actor) {
    const auto& attacker=actors.at(source);
    for(int i=0;i<static_cast<int>(triggers.size());++i) {
        const auto& t=triggers[i];
        if (!t.armed || (t.test!=9 && t.test!=23)) continue;
        const auto& targets=members(t.args[t.test==9?1:0]);
        if(std::find(targets.begin(),targets.end(),actor)==targets.end()) continue;
        if(t.test==9) {
            const auto& attackers=members(t.args[0]);
            if(std::find(attackers.begin(),attackers.end(),source)==attackers.end()) continue;
        } else {
            if (attacker.actor_class==5 || attacker.actor_class==6 || attacker.actor_class==16) continue;
            const int side=(attacker.actor_class==0 || attacker.actor_class==13 || attacker.actor_class==14)
                ? 0 : static_cast<int>(attacker.steering.profile_flags&3);
            if (side!=t.args[1]) continue;
        }
        event_first=source;event_second=actor;fire(i);
    }
    // 800a150c also records a player attack for the pilot's gun pass.
    const auto& victim=actors[actor];
    if(source==player_id && victim.active && pilot_orders(victim) && !world_->space &&
       victim.side!=attacker.side) {
        addAggressor(actor,source);
        if(objects[actor].team>=0)addAggressor(objects[actor].team,source);
    }
}

void Scenario::damage(int actor, int amount, int source,bool epp,bool blast) {
    if(actor<0 || std::size_t(actor)>=actors.size() || amount<=0) return;
    auto& a=actors[actor];
    if(!a.active) return;
    const bool aircraft=a.actor_class==1 || a.actor_class==3;
    auto overkill=[&] {
        // MAING80074bdc: a fighter breaks up immediately below -400,
        // including further hits on a still-registered falling wreck. Role14
        // transports retain their separate crash/timer path.
        if(!aircraft || aircraft_role(a,player_id)==14 || a.hull>=-400)return false;
        if(pilot_body(a) && !world_->space) {
            // PAL 80074bdc changes the body to state 21 on each hit below
            // -400. Until 800722e4 runs it still owns the same deadline
            // and may be struck again with its signed hull intact.
            // Each hit below -400 calls 800765f8, even if another
            // contact already selected state 21 on this same body.
            if(!cinematic && a.steering.visible)
                for(int j=0;j<50;++j)steering::next_random(steering_random_);
            a.steering.state=21;a.lethal_stage=1;
            return true;
        }
        a.active=false;a.destroyed=true;a.hull=0;a.lethal_stage=0;a.death_until=0;
        a.steering.state=21;removePlaced(a);
        if(objects[actor].team>=0)updateTeam(objects[actor].team,actor,false);
        return true;
    };
    if(a.ship_section() && (a.death_until || a.sinking.owner>=0)) {
        // A filmed ship still takes ordinary hits between its owner's
        // callbacks. Keep the signed remainder without restarting the fall.
        if(cinematic && a.sinking.owner>=0 && !epp)
            a.hull=int(std::max<std::int64_t>(std::int64_t(a.hull)-amount,std::numeric_limits<int>::min()));
        return;
    }
    if(a.death_until || a.lethal_stage) {
        if(aircraft) {
            if(pilot_orders(a) && a.hull<=amount && epp && amount==1 && (a.steering.profile_flags&3) &&
               !(objects[actor].flags&16)) {
                // 800749a8 enters Disable before lethal is reapplied, so
                // an intervening delivery is overwritten by command 1.
                // 80074928..80074994 creates the four lights once,
                // even on a lethal pilot. The bit persists across hits.
                if(!world_->space)for(int j=0;j<12;++j)steering::next_random(steering_random_);
                objects[actor].flags|=16;
                a.orders.accept(AircraftOrders::disable,true);
                a.orders.lethal();
            }
            a.hull-=amount;a.epp_resistance=std::min(a.epp_resistance,a.hull);
            overkill();
        }
        return;
    }
    source=source<0 ? player_id : source;
    if(a.actor_class==16) {
        // 800c8774 suppresses only direct player shots on the defender.
        // Bombcol (class 13, 8006b76c) is a separate collider, even when
        // it comes from the same projectile as the direct impact.
        if(!blast && a.protected_structure() && source==player_id)return;
        if(blast)amount*=5;
    }
    // 80074a00 and 800b8dbc pass the player MOB. Ordered pilots,
    // drivers and emplacements report from their own callbacks. Their
    // shots still apply damage, including after a new order or rearm.
    const int kind=actors.at(source).actor_class;
    if(source==player_id || (kind!=1 && kind!=3 && kind!=4 && kind!=5))
        attacked(source,actor);
    if(actor==player_id) {
        // GAMEGYRO 8010f2b8, GAMERAPT 80120898, GP3DSP 800b9ec4.
        // A tracking camera (800b4c08) or state 4 suppresses the player debit.
        // Keep the hit itself, including the spent round and its effects.
        if(!cinematic && custom_required<0 && (view_mode!=0 || success_scene_clock>=0))return;
        last_player_attacker=source;
        damage_player+=amount;
        a.hull=std::max(0,a.hull-amount);
        return;
    }
    if(timedPlacement(a)) {
        applyPlacement(a,blast?PlacementAction::blast:PlacementAction::hit,amount);
        return;
    }
    if(a.max_hull<=0) return;
    if(a.actor_class==5 && custom_required<0 && world_ && world_->retail) {
        // 800af130 leaves a gun alive at exactly zero. Neither player
        // counter changes on the subsequent lethal contact.
        const auto remaining=std::int64_t(a.hull)-std::int64_t(amount)*(blast?4:1);
        a.hull=int(std::max<std::int64_t>(remaining,0));
        if(remaining<0) {
            a.destroyed=true;
            a.active=false;
            removePlaced(a);
        }
        return;
    }
    const bool counted_kill=a.hull>0 && amount>=a.hull && source==player_id && (a.steering.profile_flags&3);
    // Keep the original signed remainder until the next lethal AI callback;
    // clamping it loses both single-hit overkill and repeated-hit thresholds.
    a.hull=aircraft?a.hull-amount:std::max(0,a.hull-amount);
    if(counted_kill)playerKill(0);
    // Script-controlled sequences, including the tail after End. Preserve
    // the separate combat controller and recorded routes in normal flight.
    if((cinematic || entry!=Entry::none) && !epp && !a.disabled && a.order!=13 &&
       aircraft_role(a,player_id)==15 && a.steering.state!=29)
        a.evasion.start(a.hull,a.steering.departure,a.order_generation,source_clock(),combat_random(a,source_clock()));
    if(a.ship_section() && !epp) {
        // 80074a68 shares damage across the hull. Keep separate authored
        // groups independent when two complete ships are on screen.
        for(const auto& group:objects) {
            if(group.kind!=-1 || group.members.size()!=3 ||
               std::find(group.members.begin(),group.members.end(),actor)==group.members.end())continue;
            unsigned mask=0;
            for(int id:group.members)if(actors[id].ship_section())mask|=1u<<(actors[id].steering.type-233);
            if(mask!=7)continue;
            // Only a complete retail hull with live city pilots has the
            // three independent callback queues used by 8007781c.
            if(world_ && world_->retail && !world_->space && steering_tables_ &&
               custom_required<0 &&
               std::all_of(group.members.begin(),group.members.end(),[&](int id) {
                   const auto& part=actors[id];
                   return part.active && part.steering.active && (!cinematic || pilot_body(part));
               })) {
                for(int id:group.members) {
                    auto& part=actors[id];
                    part.hull=part.epp_resistance=a.hull;
                    if(a.hull<=0) {
                        a.hull_sections[part.steering.type-233]=id;
                        part.orders.lethal();
                        part.sinking=ShipDescent{a.steering.type-233};
                    }
                }
                return;
            }
            // The struck section is itself a member. Snapshot its deadline
            // before advancing any of the three controllers.
            const int descent=a.steering.active ? a.steering.next_callback : int(source_clock());
            for(int id:group.members) {
                auto& part=actors[id];
                if(!part.active)continue;
                part.hull=part.epp_resistance=a.hull;
                if(a.hull>0)continue;
                // 8007781c initializes all three sections together. Gravity
                // starts on the next callback (80077ae8). State 30 lasts
                // through +3000 from there, then 31 removes the wreck.
                part.lethal_clock=descent;
                part.mission_wreck=true;
                part.steering.next_callback=part.lethal_clock+50;
                part.death_until=part.steering.next_callback+3100;
                part.steering.state=30;
                part.steering.crash.active=false;
            }
            return;
        }
    }
    if(a.actor_class==1 || a.actor_class==3) {
        if(epp && amount==1 && !(objects[actor].flags&16)) {
            a.epp_resistance-=1000;
            // 800748c4. A friendly pilot keeps flying with exhausted
            // resistance. A further EPP still costs one hull point.
            const bool city_pilot=pilot_orders(a) && !world_->space;
            if(city_pilot && a.epp_resistance<0)a.epp_resistance=-1;
            if(a.epp_resistance<0 && a.side>0) {
                // 80074928..80074988 adds a second four-light set on disable.
                if(scriptedCamera() || city_pilot)
                    for(int i=0;i<12;++i)steering::next_random(steering_random_);
                a.epp_resistance=-1;
                if(pilot_orders(a))a.orders.accept(AircraftOrders::disable,true);
                a.disabled=true; a.order=9; ++a.order_generation;
                a.steering.state=0;
                objects[actor].flags|=16;
                actorConditionChanged(34,actor);
                if(objects[actor].team>=0) updateTeam(objects[actor].team,actor,false);
                // 800a1418 wakes the armed disabled-vessel conditions immediately.
                for(int i=0;i<int(triggers.size());++i) {
                    if(triggers[i].armed && triggers[i].test==20 && matches(triggers[i])) fire(i);
                }
            }
        } else a.epp_resistance=std::min(a.epp_resistance,a.hull);
    }
    if(a.hull<=0) {
        if(a.actor_class==16) {
            // 800c8874 schedules removal at impact time + 800.
            a.death_until=int(source_clock())+800;
            return;
        }
        if(pilot_orders(a)) {
            a.orders.lethal();
            a.steering.state=0;
        }
        if(a.actor_class==4 && movie_ground_combat() && !blast && !epp &&
           (!world_->effect_visible || world_->effect_visible(a.position,a.model,a.drawable_scale))) {
            std::vector<MeshEffect> effects;
            const auto velocity=flight_math::fixed(a.velocity,256./1040);
            auto drift=velocity;
            for(auto& value:drift)value/=2;
            const auto at=action_clock_.value_or(source_clock());
            impact_sparks(effects,a.position,drift,1,at,steering_random_);
            civilian_burst_layers(effects,a.position,velocity,at,steering_random_);
        }
        if(overkill())return;
        if(world_ && steering_tables_ && ((world_->space && a.scripted_asteroid()) ||
           (!world_->space && (a.actor_class==1 || a.actor_class==3) &&
            (a.steering.type!=132 || movie_transport(a)) &&
            a.steering.type!=238 && a.steering.type!=263))) {
            //80073794 processes the lethal internal command at the retained
            //AI deadline. A negative hull alone does not remove the MOB.
            a.disabled=false;
            if(!a.lethal_stage) {
                a.lethal_clock=source_clock();
                a.lethal_in_cast=cast_combat() && (cast_arrival(a.steering.activation_clock) ||
                    (source>=0 && std::size_t(source)<actors.size() && cast_arrival(actors[source].steering.activation_clock)));
            }
            a.lethal_stage=a.steering.crash.active?3:1;
            return;
        }
        // The Orion's attackers still fly their breakaways during its
        // five-second roll. PAL keeps Destroyed armed until 800772d8
        // finishes the wreck, when steer() sets destroyed and removes it.
        if(a.steering.type==132 && world_ && !world_->space && steering_tables_) {
            a.death_until=int(std::lround(clock*1040))+5000;
            a.order=13;a.target=-1;a.disabled=false;++a.order_generation;
            if(objects[actor].team>=0) updateTeam(objects[actor].team,actor,false);
        } else {a.destroyed=true;a.active=false;removePlaced(a);}
    }
}
void Scenario::identify(int actor) {
    if(actor>=0 && std::size_t(actor)<actors.size() && actors[actor].active) {
        actors[actor].identified=true;
        actors[actor].target_classified=true;
    }
}
void Scenario::failPlayer() {result=MissionResult::failure;}
int Scenario::takePlayerDamage() {int value=damage_player;damage_player=0;return value;}

void Scenario::tick(double seconds, Vec3 player, const FlightWorld* world,bool radio_busy) {
    round_launches_.clear();
    round_impacts_.clear();
    if(result!=MissionResult::flying || !std::isfinite(seconds) || seconds<=0) return;
    if (!cinematic) actors[player_id].position=player;
    remainder+=seconds;
    constexpr double dt=.02;
    while(remainder+1e-12>=dt && result==MissionResult::flying) {
        clock+=dt; remainder-=dt;
        ++fields_;
        std::vector<int> scripted_losses;
        scripted_losses.swap(pending_destructions_);
        updatePlaced();
        synchronizeTargets();
        // A pre-scheduled order or a cut returning control and removing
        // the subject on its exact deadline precedes its last AI callback.
        if(scriptedCamera())for(int i=0;i<int(triggers.size());++i) {
            const auto& event=triggers[i];
            if(!event.armed || event.test!=1 || event.due>std::lround(clock*1040))continue;
            bool tied=false;
            for(const auto& action:event.actions) {
                const bool cut=action.code==6 && (action.args[0]==view_target || action.args[0]==viewpoint) &&
                    std::any_of(event.actions.begin(),event.actions.end(),[](const auto& a) {
                        return a.code==44 && a.args[2]==0;
                    });
                if(action.code!=2 && action.code!=3 && action.code!=4 && !cut)continue;
                for(int id:members(action.args[0])) {
                    const auto& a=actors[id];
                    const int next=a.steering.next_callback;
                    // In orbital movies a timed Move can precede the pilot
                    // by a few ticks within this same simulation field.
                    const bool earlier=world && world->space && cinematic && custom_required<0 &&
                        action.code==4 && event.due<next && next<=std::lround(clock*1040);
                    if(a.active && a.steering.active && (next==event.due || earlier))tied=true;
                }
            }
            if(tied)fireTimer(i);
        }
        // One steering pass advances every controller to the same field.
        // Deliver new orders after that pass so later actors don't execute
        // them a field early. Keep each lethal callback's timer origin.
        steering_notices_.emplace();
        steer(dt,world);
        auto notices=std::move(*steering_notices_);
        steering_notices_.reset();
        for(const auto& notice:notices) {
            if(notice.region) {
                regionChanged(*notice.when);
                continue;
            }
            const auto previous=action_clock_;
            action_clock_=notice.when;
            actorConditionChanged(10,notice.actor);
            action_clock_=previous;
        }
        for(int id:scripted_losses)
            if(actors[id].destroyed && !actors[id].active)actorConditionChanged(10,id);
        // 800982dc schedules the first event pass at 500. 8009b198
        // alternates that pass with 8009b1f0, which runs maintenance
        // alone 250 clocks later. Only the full pass scans triggers.
        const bool proximity_due=source_clock()>=next_proximity_clock_;
        const auto proximity_clock=next_proximity_clock_;
        if(proximity_due) {
            next_proximity_clock_+=poll_period_;
            // 8009a3bc checks speech and mission phase before walking events.
            // Either pending request can release the speech wait. MAING
            // consumes only one request per poll (8009a608, 8009a68c).
            const bool failure_pending=failure_request_clock>=0 && failure_scene_clock<0;
            if(success_pending_ || failure_pending) {
                const bool timeout=(success_pending_ && proximity_clock>=unsigned(success_request_clock+30000)) ||
                    (failure_pending && proximity_clock>=unsigned(failure_request_clock+30000));
                if(timeout)discard_radio_before=messages.size();
                if(!radio_busy || timeout) {
                    if(success_pending_) {
                        success_pending_=false;
                        success_scene_clock=proximity_clock;
                        // An earlier phase 5 already consumed its request.
                        // A failure still waiting for speech remains queued.
                        if(!failure_pending)failure_request_clock=failure_scene_clock=-1;
                    } else {
                        failure_scene_clock=proximity_clock;
                        success_scene_clock=-1;
                    }
                }
            }
        }
        for(int i=0;i<static_cast<int>(triggers.size());++i) {
            const auto test=triggers[i].test;
            if(test==39 || test==40 || test==27)continue;
            if((test==21 || test==22) && urbanTests())continue;
            // The original subscriptions run on registration and on changes.
            // Keep field polling for authored custom objectives.
            if(custom_required<0 && (test==10 || test==16 || test==17 || test==18 || test==19))continue;
            const bool proximity=test==2 || test==4 || test==5 || test==31 || test==32 ||
                                 (custom_required>=0 && (test==11 || test==12));
            if(proximity && !proximity_due)continue;
            if(triggers[i].armed && matches(triggers[i])) {
                if(test==1 || test==3 || test==38) {
                    fireTimer(i);
                    continue;
                }
                const auto previous=action_clock_;
                if(proximity)action_clock_=proximity_clock;
                fire(i);action_clock_=previous;
            }
        }
        // 8009b144 checks the player's open gate after the main event
        // walk. Merely entering a padded rectangle sends no notification.
        // 8009b1f0 also runs the gate walker halfway to the next
        // full pass. The first full pass is at 500, then 750, 1000, ...
        if(urbanTests() && world_->retail) {
            if(proximity_due)scriptGates(proximity_clock);
            else if(proximity_clock>500 && source_clock()>=proximity_clock-250 &&
                    pal_clock(fields_-1)<proximity_clock-250)scriptGates(proximity_clock-250);
        }
        // Original scheduled script actions at a camera deadline are consumed
        // by that callback, rather than waiting for the next 500-clock tick.
        for(auto& a:actors)if(a.active && a.actor_class==12) {
            // Arrival can issue another MoveCamera for the next clock
            // (8006f65c). A movie can owe both callbacks in one field.
            const auto& motion=camera_motion[a.id];
            for(;;) {
                const int due=motion.next;
                int target=live(a.target);
                if(target<0)target=resolveActor(a.target);
                steer_other(a,target<0?a:actors[target],dt,world);
                if(!cinematic || !a.active || a.order!=43 || motion.next<=due ||
                   motion.next>int(source_clock()))break;
            }
        }
        // Original movie End enters state4;800190b0 keeps the scene running
        // until now-End>=15000. Late camera cuts and actors remain live.
        // 8009a3bc enters failure state 5 when speech drains, with a 30000-clock
        // timeout. 80019124 keeps running the mission and its camera for 15000.
        if(failure_scene_clock>=0) {
            if(source_clock()>=unsigned(failure_scene_clock+movie_tail_clocks))result=MissionResult::failure;
        }
        // End state 4 (800190b0) leaves for the frontend 15000 clocks after it
        // began; scripts, actors and radio stay live until then.
        // It is the same state-4 path as a movie End: the 3000-clock fade
        // begins 12000 clocks in (800190d0..8001910c).
        if(success_scene_clock>=0) {
            if(cinematic_fade_clock<0 && source_clock()>=unsigned(success_scene_clock+movie_fade_delay))
                cinematic_fade_clock=source_clock();
            if(source_clock()>=unsigned(success_scene_clock+movie_tail_clocks))result=MissionResult::success;
        }
        if(cinematic && cinematic_end_clock>=0) {
            if(cinematic_fade_clock<0 && source_clock()>=unsigned(cinematic_end_clock+movie_fade_delay))
                cinematic_fade_clock=source_clock();
            if(source_clock()>=unsigned(cinematic_end_clock+movie_tail_clocks))result=MissionResult::success;
        }
    }
}
} // namespace woj::mission
