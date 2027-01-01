#pragma once

#include "flight.hpp"
#include "steering.hpp"
#include "effect_visibility.hpp"
#include "scripted_camera.hpp"
#include "steering_duel.hpp"
#include "damage_evasion.hpp"
#include "ship_descent.hpp"
#include "aircraft_orders.hpp"
#include "placement_window.hpp"
#include "steering_traffic.hpp"
#include "ambient_traffic.hpp"
#include "view_depth.hpp"
#include "lighting.hpp"
#include "model_lighting.hpp"
#include "program.hpp"
#include "camera_motion.hpp"
#include "vehicle_turret.hpp"
#include "game_clock.hpp"
#include "cinematic_tail.hpp"
#include "ground_motion.hpp"
#include "ground_body.hpp"
#include "ground_turret.hpp"
#include "team_defense.hpp"
#include "vehicle_raptor_npc.hpp"
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <iosfwd>
#include <string>
#include <vector>

namespace woj::mission {

struct ShotTiming;

enum class ObjectiveState { hidden, active, complete, failed };
enum class MissionResult { flying, success, failure };
struct MissionMessage {
    int index = -1, speaker = 0, bank = 0, channel = -1;
    bool training = false;
    std::string text;
};
struct MissionActor {
    steering::Actor steering;
    RaptorMotion npc_raptor;
    RaptorNavigation npc_raptor_navigation;
    steering::DuelPilot duel;
    steering::DamageEvasion evasion;
    steering::Guns guns;
    CraftLight engine_light;
    std::array<unsigned,4> special_effects{};
    int id = -1, model = 0, hierarchy = 0, shape_tree = 0, profile = 0;
    int presentation_model=0;
    int drawable_scale=256;
    std::uint16_t asteroid_tint=0;
    std::array<int,3> asteroid_angles{};
    std::array<int,2> asteroid_spin{};
    int asteroid_angle_clock=0;
    std::optional<steering::Matrix> asteroid_pose;
    bool scripted_asteroid() const {
        return actor_class==3 && (steering.type==238 || steering.type==263);
    }
    int actor_class = 0, side=-1, target = -1, order = 0;
    int watched_gate=-1;
    std::uint64_t watch_order=0;
    int pilot_region=-1; // Last 80098c5c region at an urban pilot callback.
    int attack_side_selector = 0;
    bool mission_wreck = false; // MOB +0x2b is 1 during the crash callback.
    AircraftOrders orders; // MOB +42, +43 and the request bit.
    int combat_strength = 0, defender_leader = -1;
    int ground_mode=0,ground_target=-1,opportunistic_target=-1,next_opportunistic_clock=0;
    unsigned ground_generation=0,ground_applied_generation=0;
    steering::GroundMotion ground_motion;
    steering::Infantry infantry;
    std::array<GroundTurret,2> ground_turret;
    bool ground_motion_active=false;
    steering::GroundBody ground_body;
    int ground_spawn_clock=0,ground_command_clock=0,ground_wake_delay=0,ground_start_phase=0,ground_body_clock=0;
    unsigned ground_body_field=0;
    bool ground_spawn_road=false,ground_spawn_ready=false;
    PairedLaserTurret paired_turret;
    int next_turret_clock=0,last_turret_clock=0;
    bool turret_initialized=false;
    unsigned order_generation = 0;
    Vec3 position{}, spawn{}, velocity{};
    steering::Vector move_offset{};
    bool arn_collision=true;
    bool medium_placement=false; // Class 6 MOB +66 selects the GRD partition.
    Vec3 collision_half{};
    bool ship_section() const {return steering.type>=233 && steering.type<=235;}
    bool protected_structure() const {return actor_class==16 && max_hull==7000;}
    bool orbital_piece(int shape,Vec3 center) const {
        // A compound can share the same SHP with another ship. The defender's
        // replacement anchor is offset from its actual piece but contains it.
        return actor_class==16 && shape==model &&
            std::abs(center.x-spawn.x)<=collision_half.x &&
            std::abs(center.y-spawn.y)<=collision_half.y &&
            std::abs(center.z-spawn.z)<=collision_half.z;
    }
    // 80070b00 offsets only the actor collider. Rendering, camera tracking,
    // targeting and the separate terrain body still use the placement.
    int collision_y_offset() const {return steering.type==233?-7122:steering.type==235?-354:0;}
    unsigned collision_class = 0;
    double yaw = 0, radius = 0;
    std::uint16_t spawn_yaw = 0;
    int spawn_flags=0;
    int hull = 0, max_hull = 0, shield_reference = 0, epp_resistance=0;
    int max_epp_resistance=0;
    void restore_hull() {hull=max_hull;epp_resistance=max_epp_resistance;}
    bool active = false, destroyed = false, hostile = false, identified = false;
    bool requires_scan=false,target_classified=false;
    bool target_known() const {return !requires_scan || target_classified;}
    bool epp_attack = false, disabled=false;
    ShipDescent sinking{};
    std::array<int,3> hull_sections{}; // Indexed by section type on the lethal pilot.
    int lethal_stage=0,lethal_clock=0; // Pending choice, crash initialization, then falling wreck.
    bool lethal_in_cast=false;
    int death_until = 0; // Original Orion's visible five-second destruction stage.
    std::string name;
};

inline int aircraft_role(const MissionActor& actor,int player) {
    if (actor.id==player) return 1003;
    if (actor.actor_class==1 || actor.actor_class==3) return actor.steering.initial.family==1?15:14;
    if (actor.actor_class==5) return 20;
    return 0;
}

class Scenario {
public:
    using Bytes = std::vector<std::uint8_t>;
    using Profiles = std::map<int, Bytes>;
    Scenario(const Bytes& mission, const Bytes& objectives, const Profiles& profiles,
             const FlightWorld* world=nullptr,bool skip_flyin=false,const AmbientTraffic* initial_traffic=nullptr,int difficulty=1,bool staged_entry=false,int required=-1, bool editor=false, bool movie=false);
    enum class Entry { none, prepared, tracking, chase, cockpit };
    Entry entry=Entry::none;
    int entry_letterbox_open=-1;
    int difficulty=1;
    AmbientTraffic civilians;
    struct CivilianDestruction {
        AmbientTraffic::Slot vehicle;
        FlightWeapon weapon=FlightWeapon::cannon;
        bool visible=true,wide=false;
        int blast_damage=0;
        Vec3 blast_origin{};
    };
    void playerKill(int counter);
    void damageCivilian(int id,int amount,bool player_origin=false,FlightWeapon weapon=FlightWeapon::cannon,
                       int blast_damage=0,Vec3 blast_origin={});
    std::vector<CivilianDestruction> takeCivilianDestruction() {
        std::vector<CivilianDestruction> result;result.swap(civilian_destruction_);return result;
    }
    unsigned& randomState() { return steering_random_; }
    void setSteeringView(const steering::View& view) { steering_view_=view; has_steering_view_=true; }
    // `extend` > 1 widens the AI's drawable classification to the displayed
    // Hor+ view ([Display] GameplayView = auto); 1 is the original view.
    void setOrbitalView(const steering::Matrix& body,steering::Vector eye,double extend=1,double fov=1) {
        orbital_view_=steering::orbital_view(body,eye);
        orbital_view_.published_clock=int(source_clock());
        widen_orbital(orbital_view_,extend,fov);
    }
    // Q14 cosine of the civilian spawn exclusion cone; 0x2d41 is the original 45 degrees.
    void setCivilianSpawnCone(int cosine) { civilian_spawn_cone_=cosine; }
    // [Camera] ExtendCivilianRange (view_depth.hpp); the default is the PAL rule.
    void setCivilianRange(const CivilianRange& range) {
        if(range==civilian_range_)return;
        civilian_range_=range;
        civilian_order_=range.extended()?AmbientTraffic::tile_order_for(2*range.radius+1):std::vector<unsigned char>{};
    }
    // Diagnostics only (verification/native-civilian-range.py): spawns and
    // retirements, and those inside the spawn cone nearer than `sight`
    // (the view's fade start), where a car appears or vanishes in plain view.
    struct CivilianStats { int spawned=0, spawned_in_sight=0, retired=0, retired_in_sight=0; };
    void setCivilianSight(int distance) { civilian_sight_=distance; }
    const CivilianStats& civilianStats() const { return civilian_stats_; }
    void setModelScales(const std::map<int,std::uint16_t>& scales) { model_scales_=&scales; }
    void setFlightWorld(const FlightWorld& world) { world_=&world; }
    void setSteeringTables(const SteeringTables& tables) { steering_tables_ = &tables; }
    void tick(double seconds, Vec3 player, const FlightWorld* world = nullptr,bool radio_busy=false);
    void damage(int actor, int amount, int source = -1,bool epp=false,bool blast=false);
    void collide(int first,int second);
    void playerCommand(WeaponEffect command,int target);
    void identify(int actor);
    void failPlayer();
    int takePlayerDamage();
    int last_player_attacker=-1; // diagnostics: source of the latest damage to the player
    struct Round {
        Vec3 position, velocity;
        double remaining;
        int shooter;
        int damage=63,type=0,actor_half=500,actor_half_y=-1,wall_half=300;
        FlightWeapon weapon=FlightWeapon::cannon;
        unsigned collision_class=0;
        WeaponBasis launch_pose{};
        int phase=0,age_clock=0;
        std::vector<int> ignored_actors{};
        int wall_region=-1,launch_clock=-1;
        bool world_contact=true;
        int paired_target=-1;
        int guide_period=0; // zero for straight rounds
    };
    const std::vector<Round>& rounds() const { return rounds_; }
    struct RoundLaunch { Vec3 position; FlightWeapon weapon; unsigned collision_class; steering::Vector muzzle_velocity; bool turret; int clock; bool special_cannon=false; };
    const std::vector<RoundLaunch>& roundLaunches() const { return round_launches_; }
    const std::vector<FlightImpact>& impacts() const { return round_impacts_; }
    // Actor IDs are original indices. Non-actor indices remain inactive.
    int player_id = -1;
    int barossa_shield=10000; // MAING 800980e0 / 80098138.
    bool cinematic = false; // Script controls the player-designated actor in movie scenes.
    int failure_request_clock=-1,failure_scene_clock=-1;
    // MAING 8009cfb8 (action 12) only requests success; the mission keeps
    // running until speech drains (8009a460, 30000-clock cap), then end state 4
    // runs another 15000 clocks (800190b0). docs/native-mission-scenario.md#success-tail--1-december-2026
    int custom_required=-1,original_player=-1;
    int success_request_clock=-1,success_scene_clock=-1;
    std::optional<std::size_t> discard_radio_before;
    int cinematic_end_clock=-1; // MAING retains the scene for15000 clocks after End.
    int cinematic_fade_clock=-1;
    std::vector<MissionActor> actors;
    // MAING800aca60 prepends; turret ties retain the first registered candidate.
    const std::vector<int>& targetRegistry() const {return target_registry_;}
    std::array<std::string,32> objective_text;
    std::array<ObjectiveState,32> objective{};
    std::uint32_t objective_total_mask=0;
    std::uint16_t enemy_kills=0,civilian_kills=0;
    std::vector<MissionMessage> messages; // Append-only; the host consumes by index.
    std::vector<int> fired; // Original event IDs in execution order.
    MissionResult result = MissionResult::flying;
    int waypointActor() const;
    bool waypointMarker(int actor) const {return objects.at(actor).kind==-2;}
    Vec3 waypoint() const;
    std::optional<CameraView> scriptedView() const;
    bool scriptedCamera() const {return cinematic || view_mode!=0 || entry==Entry::tracking || entry==Entry::chase;}
    const ScriptLighting& lighting() const {return lighting_;}
    std::uint32_t source_clock() const {return pal_clock(fields_);}
    std::uint32_t lighting_clock() const {return source_clock();}
    void returnPlayerView() {viewpoint=player_id;view_target=-1;view_mode=0;}
    int mood = 0;
    std::array<int,2> orbital_asteroids{};
    std::array<int,3> relative_motion{};
    int special_mode=0, lap_mode=0;
    std::uint64_t lap_start=0, last_lap=0, best_lap=0;
    std::uint32_t timed_start=0, lap_target=0;
    bool timed_mission=false, special_five=false;
    struct Berth { Vec3 point; bool visited=false; };
    std::vector<Berth> berths;
    struct Rearm {
        enum class Phase { flight, opening, handoff };
        std::vector<int> slots;
        std::optional<Vec3> dock;
        Phase phase=Phase::flight;
    };
    std::vector<Rearm> pending_rearms;
    // Story 7 (docs/EARNED-CAMPAIGN.md#story-7--the-rhino): Create (action 5) of a
    // second class-0 player record with a player vehicle model hands the player
    // over to it. Session::transfer_player() consumes this.
    int player_transfer=-1;
    void adopt_player(int id);
    int ground_team_group=-1;
    int wingmen=-1;
    // Read-only original script flag; bounds remain checked by the interpreter.
    bool flag(int index) const;
    void editor_state(std::ostream& out) const;
    std::map<std::array<int,3>,int> placed_replacements;
private:
    friend class Session;
    friend struct ScenarioProbe; // Controlled mission verification.
    friend class FrameInterpolation; // drawn positions only; docs/FRAME-RATE.md
    Scenario()=default;
    using Action = Instruction;
    using Trigger = Event;
    const FlightWorld* world_ = nullptr;
    struct PlacedBlast {
        int model,replacement,region,yaw,flags;
        Vec3 origin,half;
        enum Stage { scripted, damage, removal } stage;
        std::optional<unsigned> motion_seed{};
    };
    struct PendingRemoval { int actor; PlacedBlast blast; std::uint64_t due; };
    std::vector<PlacedBlast> placed_blasts_; // Drained by Session after simulation.

    std::vector<PendingRemoval> pending_removals_;
    std::vector<int> pending_destructions_; // Scripted Kill orders awaiting an actor update.
    // Full and intermediate gate walks update script subscriptions. Physics and rendering
    // track the current region independently on every field.
    int script_region_=0;
    bool has_urban_tests_=false;
    bool urbanTests() const {return has_urban_tests_ && world_ && !world_->space;}
    int pilotRegion(const steering::Vector&) const;
    void regionChanged(std::uint32_t);
    std::uint64_t watch_sequence_=0;
    void scriptGates(std::uint32_t);
    struct SteeringNotice { int actor; std::optional<std::uint32_t> when; bool region=false; };
    std::optional<std::vector<SteeringNotice>> steering_notices_;
    std::uint64_t fields_=0;
    std::vector<int> target_registry_;
    void registerTarget(const MissionActor&);
    void unregisterTarget(int);
    void synchronizeTargets();
    void unregisterActor(const MissionActor&);
    void removePlaced(const MissionActor&,bool scripted=false);
    bool timedPlacement(const MissionActor&) const;
    void applyPlacement(MissionActor&,PlacementAction,int amount=0);
    void queuePlacement(const MissionActor&,bool scripted,std::uint64_t due,std::optional<unsigned> motion_seed);
    void updatePlaced();
    void updateTeam(int team,int member,bool add);
    struct Object {
        int kind,flags=0,team=-1,leader=-1;
        std::uint8_t placement_flags=0; // Original MOB +10, independent of movement profile.
        std::vector<int> members;
        Vec3 point{};
    };
    std::vector<Object> objects;
    std::array<int,3> ship_sections_{{-1,-1,-1}}; // Active avoidance list, 800723b8.
    std::vector<Trigger> triggers;
    std::uint64_t timer_sequence_=0;
    std::vector<MissionMessage> radio;
    std::vector<double> speeds, weapon_cooldown;
    std::vector<bool> camera_arrived;
    std::vector<int> camera_speed;
    std::vector<CameraMotion> camera_motion;
    std::uint64_t flags=0;
    std::array<int,2> mission_variables{{-1,-1}};
    std::vector<std::int64_t> counts;
    int event_first=-1,event_second=-1;
    std::optional<std::uint32_t> action_clock_;
    // 800b56f8 is consumed separately from the guard against late failures.
    bool success_pending_=false;
    // GPed authored timers encode four ticks per second. The disc uses two.
    std::uint32_t poll_period_=500, next_proximity_clock_=500;
    void use_authored_conditions() {poll_period_=next_proximity_clock_=250;}
    void reserveLandingPad(MissionActor&,steering::Vector);
    int resolveActor(int reference) const;
    void writeFlag(int index,bool set);
    void actorConditionChanged(unsigned code,int actor);
    double clock=0, remainder=0;
    int damage_player=0;
    int viewpoint=-1,view_target=-1,view_mode=0;
    // Prior endpoints and deadline for a timed movie cut. Drawing before
    // the cut can still aim at a subject retired in the upper field.
    int previous_movie_eye_=-1,previous_movie_target_=-1,movie_target_clock_=-1;
    std::optional<steering::Vector> movie_draw_aim_;
    steering::Vector view_offset{};
    ScriptLighting lighting_;
    using Aggressor=steering::TeamThreat;
    std::map<int,std::vector<Aggressor>> aggressors;
    void addAggressor(int roster,int actor,std::optional<std::uint32_t> when=std::nullopt);
    void resolveAttackSide(MissionActor&,steering::Vector origin);
    struct DefenseOrder {
        int target=-1,leader=-1,code=49;
        bool pending=true;
        std::vector<int> roster;
    };
    std::map<int,DefenseOrder> defense_orders_;
    void orderTeamDefend(int team,int target,int code=49);
    void updateDefenseOrders();
    void activateEntry(int id);
    void activate(int id);
    void fireTimer(int id);
    void fire(int id);
    void attacked(int source,int victim);
    void approach_attack(MissionActor& source,const MissionActor& victim,int when,
                         const steering::Vector& origin,const steering::Vector& destination);
    void action(const Action&,const Trigger* source=nullptr);
    bool matches(const Trigger&);
    const std::vector<int>& members(int reference) const;
    int live(int reference) const;
    std::vector<Round> rounds_;
    std::vector<RoundLaunch> round_launches_;
    void launch_round(Round shot,int when,bool turret=false);
    std::vector<FlightImpact> round_impacts_;
    std::vector<double> turn_rates;
    const SteeringTables* steering_tables_ = nullptr;
    const std::map<int,std::uint16_t>* model_scales_ = nullptr;
    StreetSignals street_signals_;
    steering::View steering_view_;
    struct TrafficCut {
        std::uint32_t issued;
        steering::Vector eye,nose;
    };
    std::optional<TrafficCut> traffic_cut_;
    steering::OrbitalView orbital_view_;
    bool has_steering_view_=false;
    int civilian_spawn_cone_=0x2d41;
    CivilianRange civilian_range_{};
    std::vector<unsigned char> civilian_order_;
    int civilian_sight_=100000;
    CivilianStats civilian_stats_;
    std::vector<CivilianDestruction> civilian_destruction_;
    unsigned steering_random_ = 0;
    // A timed, non-interactive cast can share a separate stream so local
    // traffic density and player effects cannot change its flight paths.
    std::uint32_t timing_script_=0;
    const ShotTiming* shot_=nullptr;
    int shot_start_=0,background_clock_=0;
    unsigned cast_random_=0,background_index_=0;
    unsigned& movement_random(int when);
    unsigned& combat_random(const MissionActor&,int when);
    bool cast_arrival(int activation) const;
    bool cast_combat() const;
    bool cast_companion(int id) const;
    int formation_slot_=0;
    std::map<int,int> ground_turret_periods_;
    void initialize_ground_turrets(MissionActor&,int now);
    void steer_crash(MissionActor&,const FlightWorld&);
    void sink_section(MissionActor&,int when);
    bool pilot_body(const MissionActor&) const;
    bool movie_ground_combat() const;
    bool movie_transport(const MissionActor&) const;
    bool pilot_orders(const MissionActor&) const;
    void issue_order(MissionActor&);
    bool queued_aircraft(const MissionActor&,const FlightWorld&) const;
    void prepare_aircraft(MissionActor&,const FlightWorld&);
    void steer_aircraft(MissionActor&,const FlightWorld&,int until=-1,bool prepared=false);
    void steer_civilians(int region,int now,bool single=false);
    RoadTraffic road_traffic(int id,int when);
    bool begin_road(MissionActor&,int now);
    bool steer_road(MissionActor&,const MissionActor&,const FlightWorld&);
    void removeRoadVehicle(MissionActor&);
    bool roadDestination(const FlightWorld&,const steering::Vector& position,
                         steering::Vector& destination,bool route) const;
    void steer_raptor(MissionActor&,const FlightWorld&,int now);
    void start_ground(MissionActor&,int);
    bool steer_ground_motion(MissionActor&,const MissionActor*,const FlightWorld&,bool idle=false,int until=-1);
    bool steer_ground_return(MissionActor&,const MissionActor&,const FlightWorld&);
    void steer_paired_turret(MissionActor&,int now);
    std::uint64_t turret_schedule_order_=0;
    void bind_ground_turret_targets(MissionActor&);
    void steer_all_ground_turrets(const FlightWorld&,int now);
    void steer_ground_turrets(MissionActor&,const FlightWorld&,int now);
    void movementComplete(int actor);
    bool emit_gun_round(MissionActor&,int target,const steering::GunRequest&,const steering::GunRound&,const FlightWorld&,int when,
                        const steering::Matrix* basis=nullptr,bool inherit_velocity=true,int damage=-1,unsigned cannon_flags=3,bool special_cannon=false);
    void fire_bike(MissionActor&,const MissionActor&,const FlightWorld&,int when,int region);
    void steer_other(MissionActor&,const MissionActor&,double dt,const FlightWorld*);
    void advance_rounds(const FlightWorld*,int before_callback=-1);
    void steer(double dt, const FlightWorld* world);
};
} // namespace woj::mission
