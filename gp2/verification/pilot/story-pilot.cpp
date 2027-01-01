// Campaign route authoring tool (docs/EARNED-CAMPAIGN.md). A state-reading
// pilot that produces ordinary PAL digital-pad fields. Only Session::field()
// changes the game state, so the written pad replays identically with
// `./play --native --briefing --mission N --replay PAD` and through the
// frontend with --mission-inputs.
//
// Usage: woj-story-pilot ASSETS MISSION OUT.pad [--prefix PAD] [--limit FIELDS]
//        [--difficulty N] [--trace] [--hold-cargo-gate]
// --prefix replays an existing pad first (from the briefing) and the pilot
// continues from its last field, so a route can branch from a known state.
#include "flight_geometry.hpp"
#include "session.hpp"
#include "flight_events.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <cstdlib>
// Tuning knobs for route experiments (recorded in the route header).
static double knob(const char* name,double fallback){const char* v=std::getenv(name);return v&&*v?std::atof(v):fallback;}

using namespace woj::mission;
using namespace woj::mission::flight_math;

namespace {
constexpr std::array<int,8> cargo_guards{12,13,14,15,16,27,28,32};
enum class Task { none, move, fight, scan, command };
struct Goal {
    int target=-1;
    Task task=Task::none;
    int command_slot=-1;   // secondary slot that carries the command
    double above=0;        // approach this far above the target
    bool point=false;Vec3 at{};  // a fixed destination instead of an actor
    bool secondary_only=false;   // e.g. EPP to disable rather than destroy
};

// Pad bits (player_input.hpp).
constexpr unsigned CROSS=1,SQUARE=2,UP=16,DOWN=32,LEFT=64,RIGHT=128,CIRCLE=256,TRIANGLE=512,L1=1024,R1=2048;

bool fired(const Scenario& s,int event) {return std::find(s.fired.begin(),s.fired.end(),event)!=s.fired.end();}

struct Pilot {
    Session& game;
    const WorldData& world;
    int mission;
    unsigned last=0;
    int r1_wait=0;
    std::set<int> commanded;
    bool hold_cargo_gate=false, reached_gate=false, pursuing_guards=false;
    int guard_target=-1;
    // Rhino road routing (Story 7): breadth-first search over the road map's
    // ground-level road cells (16,384-unit tiles 2..40 of region 0).
    const RoadMap* roads=nullptr;
    std::vector<int> road_path;int road_goal=-1;unsigned road_planned=0;
    bool road_cell(int x,int z) const {
        const auto& r=roads->regions.at(0);
        if(x<0 || z<0 || x>=r.width || z>=r.height)return false;
        const int t=r.cells[std::size_t(z*r.width+x)].lower.tile;return t>=2 && t<=40;
    }
    // Returns a point to steer toward, or false to drive straight.
    bool road_step(Vec3 dest,Vec3& out) {
        if(!roads || roads->regions.empty())return false;
        const auto& r=roads->regions[0];
        auto cell=[&](Vec3 p){return std::array<int,2>{(int(std::floor(p.x))>>14)-r.x0,(int(std::floor(p.z))>>14)-r.z0};};
        const auto here=cell(game.flight.position),there=cell(dest);
        if(std::abs(here[0]-there[0])+std::abs(here[1]-there[1])<=2)return false;
        const int goal_key=there[1]*r.width+there[0];
        if(goal_key!=road_goal || game.fields-road_planned>=25 || road_path.empty()) {
            road_goal=goal_key;road_planned=game.fields;road_path.clear();
            std::vector<int> prev(std::size_t(r.width*r.height),-2);
            std::vector<int> queue;
            // Start from the current cell even if it is not a road cell.
            const int start=here[1]*r.width+here[0];
            if(here[0]<0 || here[1]<0 || here[0]>=r.width || here[1]>=r.height)return false;
            prev[std::size_t(start)]=-1;queue.push_back(start);
            int found=-1;
            for(std::size_t q=0;q<queue.size() && found<0;++q) {
                const int c=queue[q],x=c%r.width,z=c/r.width;
                if(std::abs(x-there[0])<=1 && std::abs(z-there[1])<=1){found=c;break;}
                const int dx[4]{1,-1,0,0},dz[4]{0,0,1,-1};
                for(int k=0;k<4;++k) {
                    const int nx=x+dx[k],nz=z+dz[k];
                    if(nx<0 || nz<0 || nx>=r.width || nz>=r.height)continue;
                    const int n=nz*r.width+nx;
                    if(prev[std::size_t(n)]!=-2)continue;
                    // Road cells, plus the goal's neighbourhood (markers sit off the road).
                    if(!road_cell(nx,nz) && !(std::abs(nx-there[0])<=1 && std::abs(nz-there[1])<=1))continue;
                    prev[std::size_t(n)]=c;queue.push_back(n);
                }
            }
            if(found<0)return false;
            for(int c=found;c!=-1;c=prev[std::size_t(c)])road_path.push_back(c);
            std::reverse(road_path.begin(),road_path.end());
        }
        // Drop cells already reached, then aim a few cells ahead.
        const int now=here[1]*r.width+here[0];
        const auto at=std::find(road_path.begin(),road_path.end(),now);
        if(at!=road_path.end())road_path.erase(road_path.begin(),at);
        if(road_path.size()<2)return false;
        const int ahead=road_path[std::min<std::size_t>(road_path.size()-1,std::size_t(knob("WOJ_PILOT_ROAD_AHEAD",3)))];
        out={double(((ahead%r.width)+r.x0)*16384+8192),dest.y,double(((ahead/r.width)+r.z0)*16384+8192)};
        return true;
    }
    // Rhino (Story 7): stuck detection and recovery.
    Vec3 rhino_mark{};int rhino_still=0,rhino_reverse=0,rhino_turn=0,rhino_uturn=0;double coast=0,coast_vmax=0;int wait_left=0;bool want_boost=false,ramp_mode=false;int boost_seq=0;unsigned boost_next=0;
    double rhino_prev_yaw=0,rhino_rate=0;unsigned rhino_rate_field=0;

    const MissionActor& actor(int id) const {return game.scenario.actors.at(std::size_t(id));}
    const MissionActor& player() const {return actor(game.scenario.player_id);}
    double range(int id) const {return length(sub(actor(id).position,game.flight.position));}

    bool blocked_line(Vec3 from,Vec3 to,double margin) const {
        const auto delta=sub(to,from);
        const double distance=length(delta);
        if(distance<1000)return false;
        for(const auto& box:world.regions.at(game.panel.world_region).solids) {
            // A target mounted in or on a structure is not hidden by it.
            if(to.x>box.min.x-3000 && to.x<box.max.x+3000 && to.z>box.min.z-3000 && to.z<box.max.z+3000 &&
               to.y>box.min.y-3000 && to.y<box.max.y+3000)continue;
            const auto hit=box_crossing(from,delta,box,{700,320,700});
            if(hit.fraction<.85 && hit.fraction<1-margin/distance)return true;
        }
        return false;
    }

    // Hostile aircraft/vehicles that are attacking or near, nearest first.
    // Mission phases where opposing-side turrets and vehicles count as threats
    // even without the hostile flag (Story 2's stronghold, after event 55).
    bool side_threats() const {return mission==2 && fired(game.scenario,55);}
    int nearest_hostile(double limit) const {
        const bool sides=side_threats();
        const bool r_turret_ok=false; // turrets are avoided, not fought (see story2)
        int best=-1;double best_cost=1e18;
        for(const auto& a:game.scenario.actors) {
            if(!a.active || a.id==game.scenario.player_id || a.disabled)continue;
            // Hostile craft, or anything on another side than the player's
            // (side 0 police, 1 gang; scenario.cpp). Class 5 are turrets.
            const bool enemy=a.hostile || (sides && a.side>0 && a.side!=player().side);
            if(!enemy)continue;
            if(a.actor_class!=1 && a.actor_class!=3 && a.actor_class!=4 && (a.actor_class!=5 || !sides || r_turret_ok) && a.actor_class!=15)continue;
            const double r=length(sub(a.position,game.flight.position));
            if(r>(a.actor_class==5?90000:limit))continue;
            double cost=r;
            if(a.target==game.scenario.player_id)cost*=.5;
            if(blocked_line(game.flight.position,a.position,4000))cost+=400000;
            if(cost<best_cost){best_cost=cost;best=a.id;}
        }
        return best;
    }

    Goal story2() const {
        const auto& s=game.scenario;
        // Objective 16: download the stronghold co-ordinates (GRND-TM, Havoc
        // slot 14) to the ground team while event 68 is armed and 94 lives.
        // The stronghold's turrets (class 5) outgun a hovering Havoc: scan
        // and command from well above them.
        if(fired(s,67) && !fired(s,68) && actor(94).active)return {94,Task::command,14,45000};
        if(fired(s,55) && !fired(s,67)) {
            const int way=s.waypointActor();
            if(way==95 || way==96 || way==94)return {way,Task::scan,-1,45000};
        }
        // Event 69 needs the stronghold (94) destroyed by the ground team:
        // wait high and out of turret range, defending against craft.
        if(fired(s,68) && actor(94).active) {
            const int threat=nearest_hostile(120000);
            if(threat>=0 && actor(threat).actor_class!=5)return {threat,Task::fight};
            Goal g{94,Task::move};g.point=true;g.at={4960000,150000,1916932};return g;
        }
        return {};
    }

    Goal story3() const {
        const auto& s=game.scenario;
        // Objective 1: disable bombers 14 and 15 (group 131) with EPP (slot 4);
        // destroying either fails it (event 13).
        if(!fired(s,16)) for(int id:{14,15}) {
            const auto& a=actor(id);
            if(a.active && !a.disabled && s.waypointActor()==id) {Goal g{id,Task::fight};g.secondary_only=true;return g;}
        }
        // Event 42 needs four stops. Prefer the bombers once they appear.
        // Event 41 fails on a bomber kill, so keep using EPP until rearm.
        if(fired(s,17) && !fired(s,42)) {
            for(int first:{5,9}) {
                int best=-1;
                for(int id=first;id<first+4;++id) {
                    const auto& a=actor(id);
                    if(!a.active || a.disabled || a.hull<=0 || a.position.y<0)continue;
                    if(best<0 || range(id)<range(best))best=id;
                }
                if(best>=0) {Goal g{best,Task::fight};g.secondary_only=true;return g;}
            }
            return {56,Task::move};
        }
        // Objective 3: land on the airbase pad (marker 43, event 43 needs
        // +-9000 vertically) to rearm; ignore threats on the way.
        if(fired(s,42) && !fired(s,43)) {Goal g{43,Task::move};g.point=true;g.at=actor(43).position;g.at.y+=2500;return g;}
        // Objective 4: the transmitter vehicles are gang-side waypoints (17, 18,
        // then group 139): attack them, escorts first when close.
        if(fired(s,43)) {
            const int way=s.waypointActor();
            if(way>=0 && actor(way).active && actor(way).side==1 && actor(way).actor_class!=0) {
                const int threat=nearest_hostile(60000);
                return {threat>=0?threat:way,Task::fight};
            }
        }
        return {};
    }

    // Story 4 onward: a waypoint that is an opposing-side object (not a
    // marker) is a target to destroy.
    Goal attack_waypoint() const {
        const auto& s=game.scenario;
        const int way=s.waypointActor();
        if(way>=0 && actor(way).active && actor(way).side>0 && actor(way).side!=player().side && actor(way).actor_class!=0 &&
           !(actor(way).requires_scan && !actor(way).identified))
            return {way,Task::fight};
        return {};
    }

    bool defending_cargo() const {
        return mission==6 && fired(game.scenario,17) && !fired(game.scenario,22);
    }

    Goal cargo_defense() {
        // Event 17 sends 12–16 through the northern gate. Waiting on the
        // Asgard side leaves room to turn as they emerge from the corridor.
        constexpr Vec3 station{4420000,70000,2500000};
        int nearest=-1;
        bool incoming=false;
        for(int id:cargo_guards) {
            if(!actor(id).active || actor(id).hull<=0)continue;
            if(id<=16)incoming=true;
            if(nearest<0 || range(id)<range(nearest))nearest=id;
        }
        if(nearest<0)return {};
        pursuing_guards=!hold_cargo_gate && !incoming;
        if(length(sub(station,game.flight.position))<35000)reached_gate=true;
        if(!reached_gate && !pursuing_guards) {
            Goal goal{nearest,Task::move};
            goal.point=true;
            goal.at=station;
            return goal;
        }
        // Keep turning toward one fighter through a crossing pass.
        if(guard_target<0 || !actor(guard_target).active || actor(guard_target).hull<=0 ||
           range(guard_target)>std::max(140000.,range(nearest)*1.6))
            guard_target=nearest;
        return {guard_target,Task::fight};
    }

    Goal escort() const {
        const auto& s=game.scenario;
        if(!fired(s,24))return {};
        if(!fired(s,26))return {17,Task::move}; // Rendezvous with the hostage craft.
        if(fired(s,31)) {
            const int way=s.waypointActor();
            return way>=0?Goal{way,Task::move}:Goal{};
        }

        // Get ahead of the escort. Open fire only after the radio order to
        // destroy the turrets. Approach an obstructed turret from outside
        // the processor footprint so that the laser clears the structure.
        int target=-1;
        double best_cost=1e20;
        for(int id:{21,22,23,24,25}) {
            // A placed gun at exactly zero strength is still firing.
            if(!actor(id).active || actor(id).hull<0)continue;
            const double cost=range(id)+(blocked_line(game.flight.position,actor(id).position,3000)?100000:0);
            if(cost<best_cost) {
                target=id;
                best_cost=cost;
            }
        }
        if(target<0)return {};
        auto at=actor(target).position;
        if(fired(s,29) && range(target)<90000 && !blocked_line(game.flight.position,at,3000))
            return {target,Task::fight};
        if(range(target)>200000)at.y=145000;
        else {
            at.y=std::min(187000.,at.y+35000);
            at.z+=at.z<2180000?-20000:20000;
            at.x+=at.x<4407000?-20000:20000;
        }
        Goal goal{target,Task::move};
        goal.point=true;
        goal.at=at;
        return goal;
    }

    Goal plan() {
        if(mission==6 && fired(game.scenario,22))return escort();
        if(defending_cargo())return cargo_defense();
        const auto& s=game.scenario;
        Goal special;
        if(mission>=4)special=attack_waypoint();
        if(mission>=5 && special.task==Task::fight && actor(special.target).actor_class==4)special.above=knob("WOJ_PILOT_ABOVE",20000);
        // From Story 5: send the wingmen (WINGMAN, slot 13) at each ground vehicle once.
        if(mission>=5 && special.task==Task::fight && (actor(special.target).actor_class==4 || actor(special.target).max_hull>=5000) &&
           game.flight.inventory.slots[13]>0 && !commanded.count(special.target)) return {special.target,Task::command,13};
        // From Story 5: ground vehicles out-gun a hovering Havoc at their own
        // height; attack them from above.
        if(mission>=5 && special.task==Task::none) {
            const int way=s.waypointActor();
            const int threat=nearest_hostile(way>=0?160000:400000);
            const int pick=(way>=0 && actor(way).hostile && actor(way).active)?way:threat;
            if(pick>=0 && actor(pick).actor_class==4) {Goal g{pick,Task::fight};g.above=20000;return g;}
        }
        if(mission==2)special=story2();
        if(mission==3)special=story3();
        if(special.task!=Task::none)return special;
        const int way=s.waypointActor();
        if(way>=0) {
            const auto& w=actor(way);
            if(w.requires_scan && !w.target_classified && !w.identified)return {way,Task::scan};
            if(w.hostile && w.active) {
                if(mission>=5 && w.max_hull>=5000 && game.flight.inventory.slots[13]>0 && !commanded.count(way))return {way,Task::command,13};
                return {way,Task::fight};
            }
        }
        // From Story 6: scripts may require scanning an actor the HUD does not
        // point at (Story 6 event 17, actor 53). Scan the nearest unscanned one.
        if(mission>=6) {
            int best=-1;double r=600000;
            for(const auto& a:s.actors)if(a.active && a.requires_scan && !a.target_classified && !a.identified && a.id!=s.player_id) {
                const double d=range(a.id);if(d<r){r=d;best=a.id;}
            }
            const int near_threat=nearest_hostile(60000);
            if(best>=0 && near_threat<0)return {best,Task::scan};
        }
        // Defend ourselves against anything close and attacking.
        const int threat=nearest_hostile(way>=0?160000:400000);
        if(threat>=0)return {threat,Task::fight};
        if(way>=0)return {way,Task::move};
        return {};
    }

    // Dome routing through gates (world.hpp GateRecord; heading as in
    // dome_route.hpp: 0 +z, 16384 +x, 32768 -z, 49152 -x).
    int region_of(Vec3 p) const {
        if(!world.sky.stars.empty())return -1;
        for(std::size_t i=0;i<world.regions.size();++i) {
            const auto& b=world.regions[i].play_bounds;
            if(p.x>=b.min.x && p.x<=b.max.x && p.z>=b.min.z && p.z<=b.max.z)return int(i);
        }
        if(mission<6)return -1;
        // Outside every play area (beyond a dome's nominal bounds): the nearest dome.
        int best=-1;double near=1e18;
        for(std::size_t i=0;i<world.regions.size();++i) {
            const auto& b=world.regions[i].play_bounds;
            const double dx=std::max({b.min.x-p.x,0.,p.x-b.max.x}),dz=std::max({b.min.z-p.z,0.,p.z-b.max.z});
            if(dx*dx+dz*dz<near){near=dx*dx+dz*dz;best=int(i);}
        }
        return best;
    }
    const GateRecord* next_gate(int from,int to) const {
        // Breadth-first over gate links; returns the first gate on a shortest route.
        if(from<0 || to<0 || from==to)return nullptr;
        std::vector<int> first(world.regions.size(),-1),seen(world.regions.size(),0);
        std::vector<int> queue{from};seen[std::size_t(from)]=1;
        std::vector<const GateRecord*> via(world.regions.size(),nullptr);
        for(std::size_t q=0;q<queue.size();++q) {
            const int r=queue[q];
            for(const auto& g:world.regions[std::size_t(r)].gates) {
                const int d=g.destination;
                if(d<0 || std::size_t(d)>=world.regions.size() || seen[std::size_t(d)])continue;
                seen[std::size_t(d)]=1;via[std::size_t(d)]=r==from?&g:via[std::size_t(r)];
                if(d==to)return via[std::size_t(d)];
                queue.push_back(d);
            }
        }
        return nullptr;
    }
    // Replaces `dest` with a gate approach or transit point when it lies in
    // another dome. Returns true while routing.
    bool route(Vec3& dest) const {
        // Still in a connecting tunnel after the dome changed: continue along
        // it at corridor height until inside the dome's play area.
        const int current=game.panel.world_region;
        const auto pos=game.flight.position;
        if(world.sky.stars.empty() && current>=0 && std::size_t(current)<world.regions.size()) {
            const auto& b=world.regions[std::size_t(current)].play_bounds;
            bool in_tunnel=false;
            for(const auto& g:world.regions[std::size_t(current)].gates) {
                const int heading=((g.heading+8192)>>14)&3;
                const double across=heading&1?std::abs(pos.z-g.location[2]):std::abs(pos.x-g.location[0]);
                const double axial=heading&1?std::abs(pos.x-g.location[0]):std::abs(pos.z-g.location[2]);
                if(across<40000 && axial<300000 && pos.y<70000)in_tunnel=true;
            }
            if(in_tunnel && region_of(dest)==current && (pos.x<b.min.x || pos.x>b.max.x || pos.z<b.min.z || pos.z>b.max.z)) {
                const double mx=std::min(60000.,(b.max.x-b.min.x)/3),mz=std::min(60000.,(b.max.z-b.min.z)/3);
                dest={std::clamp(pos.x,b.min.x+mx,b.max.x-mx),20480,std::clamp(pos.z,b.min.z+mz,b.max.z-mz)};
                return true;
            }
        }
        const auto* gate=next_gate(game.panel.world_region,region_of(dest));
        if(!gate)return false;
        const int heading=((gate->heading+8192)>>14)&3;
        const Vec3 dir{heading==1?1.:heading==3?-1.:0.,0,heading==0?1.:heading==2?-1.:0.};
        const Vec3 at{double(gate->location[0]),double(gate->location[1])+10240,double(gate->location[2])};
        const auto rel=sub(game.flight.position,at);
        const double along=rel.x*dir.x+rel.z*dir.z;
        const double lateral=std::abs(rel.x*dir.z-rel.z*dir.x);
        // CollisionData::cross_gate: the dome changes inside +-65536 (axis),
        // +-30480 (height) of the corridor centre 229376 beyond the gate.
        if(mission>=6) {
            // Line pursuit onto the corridor axis: aim 40000 ahead of our
            // projection on it, at corridor height, through the crossing box.
            if(along>-200000)dest=add(at,scale(dir,std::min(along+40000,229376.+120000)));
            else dest=add(at,scale(dir,-60000));
            return true;
        }
        if(along>-70000 && lateral<6000 && std::abs(rel.y)<9000)dest=add(at,scale(dir,229376+120000));
        else if(along>20000 && lateral<14000 && std::abs(rel.y)<18000)dest=add(at,scale(dir,229376));   // inside the corridor: rejoin its axis
        else dest=add(at,scale(dir,-50000));
        return true;
    }

    // Story 7 from event 22: the player drives the Rhino. Steer by heading
    // only, drive with Cross, and back off and turn when stuck.
    unsigned drive(const Goal& goal) {
        const auto& target=actor(goal.target);
        const auto& ship=game.flight;
        Vec3 dest=goal.point?goal.at:target.position;
        // Lead a moving target (Story 7's vehicle 5 runs a road loop).
        // Velocities are per second; lead by at most 1.5 s.
        if(goal.task==Task::fight)dest=add(dest,scale(target.velocity,std::min(1.5,length(sub(dest,ship.position))/80000)));
        const double direct=std::hypot(dest.x-ship.position.x,dest.z-ship.position.z);
        Vec3 steer_at=dest;
        const int road_after=int(knob("WOJ_PILOT_ROAD_AFTER",36));
        const bool routed=knob("WOJ_PILOT_ROAD",1)>0 && (road_after<=0 || fired(game.scenario,road_after)) &&
            direct>knob("WOJ_PILOT_ROAD_NEAR",40000) && road_step(dest,steer_at);
        const auto delta=sub(steer_at,ship.position);
        const double distance=routed?direct:std::hypot(delta.x,delta.z);
        const double yaw=std::remainder(std::atan2(delta.x,delta.z)-ship.yaw,turn);
        unsigned mask=0;
        if(length(sub(ship.position,rhino_mark))>1500){rhino_mark=ship.position;rhino_still=0;}
        else ++rhino_still;
        // On a ramp (Story 7 decks) a stall cannot be driven out uphill: back
        // straight down for a run-up instead of turning off the edge.
        const int still_limit=ramp_mode?int(knob("WOJ_PILOT_RAMP_STILL",40)):150;
        if(rhino_still>still_limit && !rhino_reverse){rhino_reverse=ramp_mode?int(knob("WOJ_PILOT_RAMP_REVERSE",90)):120;
            rhino_turn=ramp_mode?0:(game.fields/7)%2?1:-1;rhino_still=0;}
        if(rhino_reverse>0) {
            --rhino_reverse;
            mask|=TRIANGLE|(rhino_turn>0?RIGHT:rhino_turn<0?LEFT:0);
            if(!rhino_reverse)rhino_mark=ship.position;
            return mask;
        }
        // Commit to one direction for a large turn: near +-pi the error flips
        // sign every field and the Rhino would never turn round.
        if(std::abs(yaw)>2.2){if(!rhino_uturn)rhino_uturn=yaw>0?1:-1;}
        else if(std::abs(yaw)<1.2)rhino_uturn=0;
        // Yaw-rate lead (WOJ_PILOT_STEER_LEAD fields; 1 December 2026): the
        // Rhino's heading answers the pad about 20 fields late, so bang-bang
        // steering on the heading error alone overshoots by +-0.5 rad and runs
        // off the 16,384-wide deck ramps. Steer on the error predicted that
        // many fields ahead from the measured yaw rate (radians per field).
        if(game.fields==rhino_rate_field+1)rhino_rate=.7*rhino_rate+.3*std::remainder(ship.yaw-rhino_prev_yaw,turn);
        else rhino_rate=0;
        rhino_prev_yaw=ship.yaw;rhino_rate_field=game.fields;
        const double lead=ramp_mode||coast>0?knob("WOJ_PILOT_RAMP_LEAD",knob("WOJ_PILOT_STEER_LEAD",0)):knob("WOJ_PILOT_STEER_LEAD",0);
        const double turn_err=rhino_uturn?rhino_uturn:yaw-lead*rhino_rate;
        // Proportional steering: pulse the turn in proportion to the error
        // (WOJ_PILOT_STEER_FULL rad or more steers every field).
        const double full=knob("WOJ_PILOT_STEER_FULL",0);
        const bool pulse=full<=0 || (game.fields%8)<unsigned(std::ceil(std::min(1.,std::abs(turn_err)/full)*8));
        if(turn_err>.05 && pulse)mask|=RIGHT;
        if(turn_err<-.05 && pulse)mask|=LEFT;
        const bool fight=goal.task==Task::fight;
        const double stop=fight?knob("WOJ_PILOT_RHINO_RANGE",20000):3000;
        // Car steering: the Rhino turns only while it rolls (RhinoMotion::update).
        if(distance>stop || std::abs(yaw)>.3)mask|=CROSS;
        // Aiming turn inside the stop distance (1 December 2026): a stopped
        // Rhino cannot turn, so with a heading error over
        // WOJ_PILOT_RHINO_AIM_TURN it creeps forward (Cross on half the
        // fields) or, closer than WOJ_PILOT_RHINO_AIM_BACK, reverses with the
        // turn mirrored. On Story 7's deck 2 it otherwise stopped 0.2 rad off
        // droid 13 and never fired.
        if(fight && distance<=stop && std::abs(yaw)>knob("WOJ_PILOT_RHINO_AIM_TURN",0) && knob("WOJ_PILOT_RHINO_AIM_TURN",0)>0) {
            if(distance<knob("WOJ_PILOT_RHINO_AIM_BACK",3500)) {
                const unsigned turn_bits=mask&(LEFT|RIGHT);
                mask=(mask&~(LEFT|RIGHT|CROSS))|TRIANGLE|(turn_bits&LEFT?RIGHT:0)|(turn_bits&RIGHT?LEFT:0);
            } else if(game.fields%4<2)mask|=CROSS;
        }
        // Rhino boost (update_pedals): with forward speed >= 10,500, two quick
        // re-presses of forward double the drive for up to 6,000 clocks.
        if(want_boost && (mask&CROSS) && !ship.rhino.boost && ship.rhino.forward>=10500 && game.fields>=boost_next && !boost_seq)boost_seq=1;
        if(boost_seq) {
            if(boost_seq%2)mask&=~CROSS; else mask|=CROSS;
            if(++boost_seq>6){boost_seq=0;boost_next=game.fields+60;}
            return mask;
        }
        // Ramp approach speed cap (WOJ_PILOT_RAMP_VMAX, units per second).
        if(coast_vmax>0 && std::hypot(ship.velocity.x,ship.velocity.z)>coast_vmax)mask&=~CROSS;
        // Coast while correcting a heading error larger than `coast` (ramps).
        if(coast>0 && std::abs(yaw)>coast && std::hypot(ship.velocity.x,ship.velocity.z)>15000)mask&=~CROSS;
        if(knob("WOJ_PILOT_RHINO_DEBUG",0)>0 && game.fields%(std::getenv("WOJ_PILOT_RHINO_EVERY")?std::atoi(std::getenv("WOJ_PILOT_RHINO_EVERY")):50)==0)
            std::cerr<<"drive field "<<game.fields<<" target "<<goal.target<<" task "<<int(goal.task)<<" yawerr "<<yaw<<" dist "<<int(distance)
                     <<" mask "<<std::hex<<mask<<std::dec<<" still "<<rhino_still<<" pos "<<int(ship.position.x)<<","<<int(ship.position.z)
                     <<" vel "<<int(ship.velocity.x)<<","<<int(ship.velocity.z)<<" yaw "<<ship.yaw<<" pitch "<<ship.pitch<<" y "<<int(ship.position.y)<<" routed "<<routed<<" path "<<road_path.size()
                     <<" steer "<<int(steer_at.x)<<","<<int(steer_at.z)<<" rh "<<ship.rhino.forward<<"/"<<ship.rhino.throttle<<"/"<<ship.rhino.ground<<"/"<<ship.rhino.mode<<"/"<<ship.rhino.boost<<" sp "<<ship.rhino.surface_pitch<<" bp "<<ship.rhino.body_pitch<<" rc "<<ship.repeated_contacts<<" vy "<<int(ship.velocity.y)<<"\n";
        if(fight && (target.actor_class==1 || target.actor_class==3)) {
            // Aircraft: the level cannon (muzzle about 2000 above the body)
            // only reaches craft near gun height; hold fire otherwise so the
            // charge is kept for the droids.
            const double gun=ship.position.y+2000;
            if(std::abs(target.position.y-gun)<knob("WOJ_PILOT_RHINO_AIR_BAND",2500) &&
               std::abs(yaw)<std::max(.02,knob("WOJ_PILOT_RHINO_AIR_AIM",2500)/std::max(1.,distance)))mask|=SQUARE;
        } else if(fight && std::abs(yaw)<std::max(.15,std::atan2(knob("WOJ_PILOT_RHINO_FIRE_HALF",0),std::max(1.,distance))))mask|=SQUARE;
        // WOJ_PILOT_RHINO_FIRE_HALF (1 December 2026): fire while the target's
        // half-width covers the heading error. Story 7's last droids (model
        // 7297, half 4,000) pass close at 6,000 units/s, and the fixed 0.15
        // rad gate let the Rhino fire about once a second.
        // Seekers home: launch whenever the target is acquired.
        const auto& inv=ship.inventory;
        if(fight && ship.aimed_actor==goal.target && inv.secondary>=0 && inv.secondary<4 && inv.slots[inv.secondary]>0 && distance>knob("WOJ_PILOT_RHINO_LOB_MIN",15000) &&
           (target.actor_class==4 || (knob("WOJ_PILOT_RHINO_LOB_AIR",0)>0 && distance<knob("WOJ_PILOT_RHINO_LOB_AIR",0))) && !(last&CIRCLE))mask|=CIRCLE;
        return mask;
    }

    unsigned field() {
        if(game.panel.screen==Screen::briefing || game.panel.screen==Screen::training)
            return (last & CROSS) ? 0 : CROSS;
        if(game.panel.screen!=Screen::flight)return 0;
        // WOJ_PILOT_WAIT=N: hold the pad released for N fields after the prefix
        // (shifts the timing of every later contact; used by route searches).
        if(wait_left>0){--wait_left;return 0;}
        const auto goal=plan();
        if(goal.target<0)return 0;
        if(game.flight.inventory.vehicle==PlayerVehicle::rhino) {
            // Aircraft are left to the wingmen; the Rhino fights the hostile
            // waypoint and nearby ground vehicles, otherwise follows the waypoint.
            const int way=game.scenario.waypointActor();
            // Story 7's raised decks (road-map rows 89 and 77): the north lane of
            // a two-lane road climbs east from ramp foot 131 (markers 134, 102,
            // police craft 24/25) or west from foot 132 (135, 98, droids 13/14).
            // A target on a deck is reached by entering the road segment at its
            // far end (about 68,000 units behind the foot), merging into the ramp
            // lane and climbing. Droids found there are fought on the deck.
            auto deck_of=[&](const Vec3& t)->int {
                if(mission!=7 || t.y<20000)return -1;
                if(std::abs(t.z-actor(131).position.z)<20000)return 0;
                if(std::abs(t.z-actor(132).position.z)<20000)return 1;
                return -1;
            };
            auto deck_goal=[&](int deck,int target,bool fight)->unsigned {
                const bool east=deck==0;
                const auto foot=actor(east?131:132).position;
                const auto tgt=actor(target).position;
                const double dir=east?1:-1;
                const auto& p=game.flight.position;
                const double along=(p.x-foot.x)*dir;
                const double back=knob("WOJ_PILOT_RAMP_BACK",68000);
                const bool on_deck=p.y>std::max(foot.y-3000,knob("WOJ_PILOT_DECK_MIN_Y",4500)) && std::abs(p.z-foot.z)<20000 && along>-20000;
                if(fight && on_deck && p.y>tgt.y-15000 && range(target)<knob("WOJ_PILOT_DECK_FIGHT",40000))return drive({target,Task::fight});
                // Past the foot but still below DECK_MIN_Y the Rhino is on the
                // ramp's first cells: keep it lined (1 December 2026). The old
                // `along<5000` gap sent it back to the run-up point for a few
                // fields, road routing ordered a U-turn and the swerve threw it
                // off the 16,384-wide ramp at y 10,000-29,000.
                const bool climbing=along>=5000 && p.y>foot.y-1500 && std::abs(p.z-foot.z)<12000;
                const bool lined=on_deck || climbing || (std::abs(p.z-foot.z)<knob("WOJ_PILOT_RAMP_LANE",20000) && along>-(back+25000) && along<5000);
                Goal g{target,Task::move};g.point=true;
                const double lane_z=foot.z-game.flight.velocity.z*knob("WOJ_PILOT_RAMP_DAMP",0);
                // Stop at the target rather than driving on along the deck.
                const double ahead=std::min(knob("WOJ_PILOT_RAMP_AHEAD",30000),std::max(0.,(tgt.x-p.x)*dir));
                g.at=lined?Vec3{p.x+dir*ahead,foot.y,lane_z}:Vec3{foot.x-dir*back,foot.y,foot.z};
                coast=lined?knob("WOJ_PILOT_RAMP_COAST",0):0;
                coast_vmax=lined && !on_deck?knob("WOJ_PILOT_RAMP_VMAX",0):0;
                want_boost=knob("WOJ_PILOT_RAMP_BOOST",0)>0 && (on_deck || (lined && along>-knob("WOJ_PILOT_RAMP_BOOST",0)));
                ramp_mode=on_deck;
                const auto mask=drive(g);coast=0;coast_vmax=0;want_boost=false;ramp_mode=false;return mask;
            };
            // A fight target on a deck is reached by climbing it.
            auto engage=[&](int id)->unsigned {
                const int deck=deck_of(actor(id).position);
                if(deck>=0 && game.flight.position.y<actor(id).position.y-15000)return deck_goal(deck,id,true);
                if(deck>=0)return deck_goal(deck,id,true);
                return drive({id,Task::fight});
            };
            int ground=-1;double near=knob("WOJ_PILOT_RHINO_THREAT",30000);
            for(const auto& a:game.scenario.actors)
                if(a.active && a.hull>0 && a.hostile && a.actor_class==4 && range(a.id)<near){near=range(a.id);ground=a.id;}
            if(ground>=0)return engage(ground);
            // Aircraft on a low attack run are within the level cannon's reach.
            int low=-1;double low_range=knob("WOJ_PILOT_RHINO_AIR",50000);
            for(const auto& a:game.scenario.actors)
                if(a.active && a.hull>0 && a.hostile && (a.actor_class==1 || a.actor_class==3) &&
                   a.position.y<game.flight.position.y+knob("WOJ_PILOT_RHINO_AIR_HEIGHT",9000) && range(a.id)<low_range){low_range=range(a.id);low=a.id;}
            if(low>=0)return drive({low,Task::fight});
            // Story 7: the power sources 27, 28 and 29 are entered, not destroyed
            // (events 47/56/68 complete objectives; 44/55/67 fail objective 1).
            if(mission==7 && (way==27 || way==28 || way==29))return drive({way,Task::move});
            if(way>=0 && actor(way).actor_class==0) {
                const int deck=deck_of(actor(way).position);
                if(deck>=0 && (game.flight.position.y<actor(way).position.y-12000 ||
                               std::abs(game.flight.position.z-actor(way).position.z)<20000))return deck_goal(deck,way,false);
            }
            const auto special=attack_waypoint();
            if(special.task==Task::fight)return engage(special.target);
            // Story 7: at a reached marker the script waits for a droid to be
            // destroyed (events 41, 54): hunt the nearest hostile ground vehicle.
            if(mission==7 && way>=0 && actor(way).actor_class==0 && range(way)<knob("WOJ_PILOT_RHINO_HUNT_AT",60000)) {
                int prey=-1;double best=knob("WOJ_PILOT_RHINO_HUNT",400000);
                for(const auto& a:game.scenario.actors)
                    if(a.active && a.hull>0 && (a.hostile || a.side>0) && a.actor_class==4 && range(a.id)<best){best=range(a.id);prey=a.id;}
                if(prey>=0)return engage(prey);
            }
            if(way>=0 && actor(way).active && actor(way).hostile && actor(way).actor_class!=0)return drive({way,Task::fight});
            if(way>=0)return drive({way,Task::move});
            return drive(goal);
        }
        const auto& target=actor(goal.target);
        const auto& ship=game.flight;
        Vec3 dest=goal.point?goal.at:target.position;
        dest.y+=goal.above;
        if(!goal.point && (target.actor_class==0 || game.scenario.waypointMarker(goal.target))) {
            // Markers sit on rooftops or inside volumes: approach above them.
            for(const auto& b:world.regions.at(game.panel.world_region).solids)
                if(dest.x>b.min.x && dest.x<b.max.x && dest.z>b.min.z && dest.z<b.max.z && dest.y>=b.min.y && dest.y<b.max.y+2000)
                    dest.y=b.max.y+2000;
        }
        const bool guard_fight=defending_cargo() && goal.task==Task::fight;
        const bool routing=!guard_fight && route(dest);
        Vec3 delta=sub(dest,ship.position);
        double distance=length(delta);
        const double horizontal=std::hypot(delta.x,delta.z);
        const bool blocked=!routing && distance>1000 && blocked_line(ship.position,dest,5000);
        const bool turrets=mission==6 && fired(game.scenario,26) && !fired(game.scenario,31);
        const bool avoid=!guard_fight && !(turrets && goal.point) && blocked && (goal.task!=Task::move || distance>17000);
        if(avoid)dest.y=std::max(dest.y,ship.position.y+50000);
        else if(goal.task==Task::fight)dest=add(dest,scale(target.velocity,distance/(75000*4.0625)));
        delta=sub(dest,ship.position);
        distance=length(delta);
        // High stand-off (Goal::above): once high enough and within range,
        // hold and point the nose down at the target itself.
        const double target_horizontal=std::hypot(target.position.x-ship.position.x,target.position.z-ship.position.z);
        const bool overhead=goal.above>0 && !goal.point && !routing && !avoid &&
            target_horizontal<(goal.task==Task::scan?55000:goal.task==Task::fight?knob("WOJ_PILOT_OVERHEAD",25000):80000) && ship.position.y>target.position.y+goal.above*.6;
        if(overhead){delta=sub(target.position,ship.position);distance=length(delta);}
        const double yaw=std::remainder(std::atan2(delta.x,delta.z)-ship.yaw,turn);
        const double pitch=std::atan2(delta.y,std::hypot(delta.x,delta.z))-ship.pitch;
        const auto relative=sub(target.velocity,ship.velocity);
        const double bearing_speed=(relative.x*delta.z-relative.z*delta.x)/std::max(1.,delta.x*delta.x+delta.z*delta.z);
        const double steer=yaw-ship.roll*.63+std::clamp(bearing_speed,-5.,5.)*.15;
        unsigned mask=0;
        if(steer>.018)mask|=RIGHT;
        if(steer<-.018)mask|=LEFT;
        if(pitch>.01)mask|=DOWN;
        if(pitch<-.01)mask|=UP;
        const double hold_range=goal.secondary_only?25000:goal.task==Task::scan?60000:goal.task==Task::command?90000:goal.task==Task::fight?(mission>=5 && target.actor_class==4?15000.:mission>=6?150000.:120000.):0;
        const bool strafe=goal.task==Task::fight && target.actor_class==4 && knob("WOJ_PILOT_STRAFE",0)>0;
        const bool hold=guard_fight ? (!pursuing_guards || distance<=45000) :
            (overhead && !strafe) || (!routing && goal.task!=Task::move && !avoid && goal.above==0 && distance<hold_range);
        if(!hold && std::abs(yaw)<.65 && std::abs(pitch)<.55 && distance>2500)mask|=CROSS;
        if(avoid && horizontal>5000)mask|=L1;
        const bool aligned=!avoid && std::abs(yaw)<.12 && std::abs(pitch)<.12;
        if(guard_fight) {
            // R1 cycles to WINGMAN, SEEKER or SIREN. Circle acts on the acquired craft.
            int want=2;
            if(!commanded.count(goal.target) && ship.inventory.slots[13]>0)want=13;
            else if(ship.inventory.slots[2]<=0)want=ship.inventory.slots[10]>0?10:13;
            if(ship.inventory.secondary!=want) {
                if(!ship.armament.queued_cycles && !(last&R1))mask|=R1;
            } else if(ship.aimed_actor==goal.target) {
                mask|=CIRCLE;
                if(want==13 && ship.armament.clock-ship.armament.command_last>1500)commanded.insert(goal.target);
            }
            if(distance<175000 && std::abs(yaw)<.20 && std::abs(pitch)<.20 && ship.inventory.slots[ship.inventory.primary]>4)mask|=SQUARE;
        } else if(goal.task==Task::fight && goal.secondary_only) {
            if(ship.inventory.secondary!=4) {if(r1_wait>0)--r1_wait;else if(!(last & R1)){mask|=R1;r1_wait=6;}}
            else if(aligned && ship.aimed_actor==goal.target)mask|=CIRCLE;
        } else if(goal.task==Task::fight && mission>=5) {
            // Secondary weapons are kept for targets that need them: seekers
            // first for ground vehicles, Vanguard (3) and Gemini (8) first
            // for heavy craft such as Story 5's gunboat (hull >= 5000).
            const auto& inv=ship.inventory;
            const bool vehicle=target.actor_class==4,heavy=target.max_hull>=5000;
            int want=-1;
            const std::array<int,3> order=heavy?std::array<int,3>{3,8,2}:std::array<int,3>{2,3,8};
            if(heavy || vehicle)for(int slot:order)if(inv.slots[slot]>0){want=slot;break;}
            // From Story 6: seekers also for acquired aircraft out of cannon reach.
            if(want<0 && mission>=6 && (target.actor_class==1 || target.actor_class==3) && inv.slots[2]>0 && distance>30000)want=2;
            if(want>=0 && inv.secondary!=want) {if(r1_wait>0)--r1_wait;else if(!(last & R1)){mask|=R1;r1_wait=6;}}
            if(aligned && (!(vehicle || heavy) || ship.aimed_actor==goal.target)) {   // conserve cannon on vehicles and heavy craft
                mask|=SQUARE;
                if(want>=0 && inv.secondary==want && ship.aimed_actor==goal.target && distance>4000 && !(last & CIRCLE))mask|=CIRCLE;
            }
        } else if(goal.task==Task::fight && aligned) {
            mask|=SQUARE;
            if(ship.aimed_actor==goal.target && distance>15000 && ship.inventory.secondary>=0 && ship.inventory.secondary<13)mask|=CIRCLE;
        }
        if(goal.task==Task::command) {
            // Cycle the secondary weapon (R1 edges) to the command slot, then
            // fire it (Circle) once the reticle has acquired the target.
            if(ship.inventory.secondary!=goal.command_slot) {
                if(r1_wait>0)--r1_wait;
                else if(!(last & R1)) {mask|=R1;r1_wait=6;}
            } else if(aligned && ship.aimed_actor==goal.target && !(last & CIRCLE)) {mask|=CIRCLE;if(goal.command_slot==13)commanded.insert(goal.target);}
            else if(goal.command_slot==13 && aligned && ship.aimed_actor<0 && range(goal.target)<40000 && !(last & CIRCLE)) {mask|=CIRCLE;commanded.insert(goal.target);}
        }
        return mask;
    }
};
}

int main(int argc,char** argv) {
    if(argc<4){std::cerr<<"Usage: woj-story-pilot ASSETS MISSION OUT.pad [--prefix PAD] [--limit FIELDS] [--difficulty N] [--trace] [--hold-cargo-gate]\n";return 2;}
    const std::filesystem::path assets=argv[1];
    const int mission=std::stoi(argv[2]);
    std::string prefix;unsigned limit=150000;int difficulty=1;bool trace=false,hold_cargo_gate=false;unsigned trace_from=~0u;
    for(int i=4;i<argc;++i) {
        const std::string a=argv[i];
        if(a=="--prefix")prefix=argv[++i];
        else if(a=="--limit")limit=unsigned(std::stoul(argv[++i]));
        else if(a=="--difficulty")difficulty=std::stoi(argv[++i]);
        else if(a=="--trace")trace=true;
        else if(a=="--hold-cargo-gate")hold_cargo_gate=true;
        else if(a=="--trace-from"){trace=true;trace_from=unsigned(std::stoul(argv[++i]));}
        else throw std::runtime_error("Unknown option "+a);
    }
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    if(std::getenv("WOJ_PILOT_BASIS_TEST")) {
        // Which way does launch_basis(pitch) turn a level forward axis?
        const auto tables=load_steering_tables(assets/"steering.bin");
        WeaponBasis level{16384,0,0, 0,16384,0, 0,0,16384};
        for(int pitch:{-8192,-800,1500}) {
            const auto b=launch_basis(tables,level,0,pitch);
            std::cout<<"pitch "<<pitch<<" forward "<<b[6]<<","<<b[7]<<","<<b[8]<<" up "<<b[3]<<","<<b[4]<<","<<b[5]<<"\n";
        }
        const auto weapons=WeaponAssets::load(assets/"player-weapons.bin");
        for(const auto& [type,m]:weapons.missiles)
            std::cout<<"missile "<<type<<" flags "<<std::hex<<m.flags<<std::dec<<" turn "<<m.turn_rate<<"/"<<m.turn_limit<<" life "<<m.urban_life
                     <<" launch "<<m.launch_speed<<" period "<<m.period<<" ignition "<<m.ignition<<" damage "<<m.damage<<" cruise "<<m.cruise<<"\n";
        std::cout<<"muzzles";for(const auto& mz:weapons.muzzles)std::cout<<" ("<<mz[0]<<","<<mz[1]<<","<<mz[2]<<")";std::cout<<"\n";
        const auto body=steering::body_matrix(tables,0,0,0);
        std::cout<<"level body_matrix";for(int v:body)std::cout<<' '<<v;std::cout<<"\n";
        const auto b=launch_basis(tables,body,0,-8192);
        std::cout<<"body pitch -8192 forward "<<b[6]<<","<<b[7]<<","<<b[8]<<"\n";
        return 0;
    }
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,difficulty);
    std::ofstream route(argv[3]);
    route.exceptions(std::ios::badbit|std::ios::failbit);
    route<<"# "<<game.mission_title()<<" | woj-story-pilot route from the briefing (docs/EARNED-CAMPAIGN.md).\n";
    for(const char* k:{"WOJ_PILOT_ABOVE","WOJ_PILOT_OVERHEAD","WOJ_PILOT_STRAFE"})if(std::getenv(k))route<<"# "<<k<<"="<<std::getenv(k)<<"\n";
    unsigned last=0,count=0;
    auto flush=[&]{if(count)route<<"run "<<count<<" "<<std::hex<<last<<std::dec<<"\n";count=0;};
    std::size_t seen=0;
    std::array<ObjectiveState,32> objectives=game.scenario.objective;
    auto note=[&] {
        while(seen<game.scenario.fired.size()) {
            const int e=game.scenario.fired[seen++];
            flush();
            route<<"# field "<<game.fields<<" event "<<e<<" hull "<<game.scenario.actors.at(game.scenario.player_id).hull<<"\n";
            if(trace){std::cerr<<"event "<<e<<" ";game.report(std::cerr);}
        }
        for(int i=0;i<32;++i)if(game.scenario.objective[i]!=objectives[i]) {
            objectives[i]=game.scenario.objective[i];
            flush();
            route<<"snap objective"<<i<<"-"<<int(objectives[i])<<"-f"<<game.fields<<"\n";
            std::cerr<<"objective "<<i<<" -> "<<int(objectives[i])<<" ";game.report(std::cerr);
        }
    };
    const bool trace_feedback=std::getenv("WOJ_PILOT_FEEDBACK")!=nullptr;
    auto step=[&](unsigned mask) {
        if(mask!=last)flush();
        const woj::controls::FlightEvents prior(game.scenario,game.flight);
        const bool flying=game.panel.screen==Screen::flight;
        last=mask;++count;game.field(mask);note();
        if(trace_feedback && flying && game.panel.screen==Screen::flight) {
            const auto p=prior.after(game.scenario,game.flight);
            if(p.motors) {
                const auto& f=p.force;
                std::cerr<<"PULSE "<<game.fields<<" "<<int(game.flight.inventory.vehicle)<<" "<<p.motors<<" "<<int(f.wave)
                         <<" "<<f.magnitude<<" "<<f.direction<<" "<<f.duration<<" "<<f.period<<" "<<game.flight.contact_damage<<"\n";
            }
        }
        if(std::getenv("WOJ_PILOT_DAMAGE")) {
            static int before=-1;
            const int now=game.scenario.actors.at(game.scenario.player_id).hull;
            if(before>=0 && now<before){const int src=game.scenario.last_player_attacker;std::cerr<<"damage field "<<game.fields<<" "<<before-now<<" from "<<src<<" contact "<<game.flight.contact_damage<<" contacts "<<game.flight.contacts.size();if(src>=0){const auto& a=game.scenario.actors.at(src);std::cerr<<" range "<<int(length(sub(a.position,game.flight.position)))<<" height "<<int(a.position.y-game.flight.position.y);}std::cerr<<"\n";}
            before=now;
        }
        if(std::getenv("WOJ_PILOT_SHOTS"))for(const auto& p:game.flight.projectiles)if(p.weapon!=FlightWeapon::cannon)
            std::cerr<<"shot field "<<game.fields<<" type "<<p.type<<" age "<<p.age<<" at "<<int(p.position.x)<<","<<int(p.position.y)<<","<<int(p.position.z)
                     <<" vel "<<int(p.velocity.x)<<","<<int(p.velocity.y)<<","<<int(p.velocity.z)<<" phase "<<p.phase<<"\n";
        if(std::getenv("WOJ_PILOT_IMPACTS"))for(const auto& i:game.flight.impacts)
            std::cerr<<"impact field "<<game.fields<<" weapon "<<int(i.weapon)<<" actor "<<i.actor_id<<" exp "<<i.expired<<" at "<<int(i.position.x)<<","<<int(i.position.y)<<","<<int(i.position.z)<<"\n";
        if(trace && mission==6 && fired(game.scenario,17) && !fired(game.scenario,22)) {
            for(const auto& shot:game.flight.armament.requests) {
                if(shot.effect==WeaponEffect::wingman || shot.effect==WeaponEffect::missile)
                    std::cerr<<"field "<<game.fields<<" secondary "<<game.flight.inventory.secondary
                             <<" target "<<shot.target<<" acquired "<<game.flight.aimed_actor<<"\n";
            }
        }
    };
    if(const char* probe=std::getenv("WOJ_PILOT_PROBE")) {
        // WOJ_PILOT_PROBE=x,y,z,dx,dz: sweep a Rhino-sized point (half 200,1,200)
        // through the original scene collision from (x,y,z) along (dx,dz) per tick.
        double x,y,z,dx,dz;std::sscanf(probe,"%lf,%lf,%lf,%lf,%lf",&x,&y,&z,&dx,&dz);
        CollisionVector pos{int(x)*256,int(y)*256,int(z)*256},vel{int(dx),0,int(dz)},half{200*256,256,200*256};
        const auto hit=world.collision.sweep(0,pos,vel,4000,half,false);
        std::cout<<"hit tick "<<hit.tick<<" kind "<<hit.kind<<" shape "<<hit.shape<<" normal "<<hit.normal[0]<<","<<hit.normal[1]<<","<<hit.normal[2]
                 <<" at x "<<(x+double(dx)*hit.tick/256)<<"\n";
        return 0;
    }
    if(const char* near=std::getenv("WOJ_PILOT_SOLIDS")) {
        // WOJ_PILOT_SOLIDS=x,y,z,r: world collision boxes and actor spawns within r.
        double x,y,z,r;std::sscanf(near,"%lf,%lf,%lf,%lf",&x,&y,&z,&r);
        const auto& w=world;
        for(std::size_t i=0;i<w.regions.size();++i)for(const auto& b:w.regions[i].solids)
            if(b.max.x>x-r && b.min.x<x+r && b.max.y>y-r && b.min.y<y+r && b.max.z>z-r && b.min.z<z+r)
                std::cout<<"region "<<i<<" solid "<<b.min.x<<","<<b.min.y<<","<<b.min.z<<" .. "<<b.max.x<<","<<b.max.y<<","<<b.max.z<<"\n";
        for(const auto& g:world.collision.gates) {
            const auto c=g.trigger_center(),h=g.trigger_half();
            std::cout<<"gate source "<<g.source<<" dest "<<g.destination<<" ordinal "<<g.ordinal<<" open "<<g.open<<" pos "<<g.position[0]<<","<<g.position[1]<<","<<g.position[2]
                     <<" yaw "<<g.yaw<<" width "<<g.width<<" trigger "<<c[0]<<","<<c[1]<<","<<c[2]<<" half "<<h[0]<<","<<h[1]<<","<<h[2]<<" raw "<<g.raw_height()<<"\n";
        }
        for(const auto& a:game.scenario.actors)if(a.model && std::abs(a.spawn.x-x)<r && std::abs(a.spawn.y-y)<r && std::abs(a.spawn.z-z)<r)
            std::cout<<"actor "<<a.id<<" class "<<a.actor_class<<" model "<<a.model<<" spawn "<<a.spawn.x<<","<<a.spawn.y<<","<<a.spawn.z<<" half "<<a.collision_half.x<<","<<a.collision_half.y<<","<<a.collision_half.z<<"\n";
        return 0;
    }
    if(const char* box=std::getenv("WOJ_PILOT_CELLS")) {
        // WOJ_PILOT_CELLS=x0,x1,z0,z1 (road-map columns/rows): lower and upper tile/rotation/height.
        int x0,x1,z0,z1;std::sscanf(box,"%d,%d,%d,%d",&x0,&x1,&z0,&z1);
        const auto tables=load_steering_tables(assets/"steering.bin");
        const auto& r=tables.roads.regions.at(0);
        for(int z=z1;z>=z0;--z) {
            std::cout<<"z"<<z<<" ("<<(z+r.z0)*16384<<"):";
            for(int x=x0;x<=x1;++x) {const auto& c=r.cells[std::size_t(z*r.width+x)];
                std::cout<<" "<<x<<":"<<c.lower.tile<<"/"<<c.lower.height<<(c.upper.tile?"^"+std::to_string(c.upper.tile)+"/"+std::to_string(c.upper.height):"");}
            std::cout<<"\n";
        }
        return 0;
    }
    if(const char* marks=std::getenv("WOJ_PILOT_ROADMAP")) {
        // ASCII road map of region 0: '#' ground road, '=' upper deck only,
        // '+' both, '.' none; listed actors as letters a, b, c ... (north up = -z).
        const auto tables=load_steering_tables(assets/"steering.bin");
        const auto& r=tables.roads.regions.at(0);
        std::vector<std::string> rows(std::size_t(r.height),std::string(std::size_t(r.width),'.'));
        for(int z=0;z<r.height;++z)for(int x=0;x<r.width;++x) {
            const auto& c=r.cells[std::size_t(z*r.width+x)];
            const bool lo=c.lower.tile>=2 && c.lower.tile<=40,up=c.upper.tile!=0;
            rows[std::size_t(z)][std::size_t(x)]=lo&&up?'+':lo?'#':up?'=':'.';
        }
        std::istringstream ids(marks);char letter='a';
        for(std::string tok;std::getline(ids,tok,',');++letter) {
            const auto& a=game.scenario.actors.at(std::size_t(std::stoi(tok)));
            const int x=(int(a.spawn.x)>>14)-r.x0,z=(int(a.spawn.z)>>14)-r.z0;
            std::cout<<letter<<"="<<tok<<" ";
            if(x>=0 && z>=0 && x<r.width && z<r.height)rows[std::size_t(z)][std::size_t(x)]=letter;
        }
        std::cout<<"\nx0 "<<r.x0<<" z0 "<<r.z0<<" "<<r.width<<"x"<<r.height<<"\n";
        for(int z=r.height-1;z>=0;--z)std::cout<<rows[std::size_t(z)]<<"\n";
        return 0;
    }
    Pilot pilot{game,world,mission};
    const auto road_tables=load_steering_tables(assets/"steering.bin");
    pilot.roads=&road_tables.roads;
    pilot.hold_cargo_gate=hold_cargo_gate;
    pilot.wait_left=int(knob("WOJ_PILOT_WAIT",0));
    if(hold_cargo_gate)route<<"# --hold-cargo-gate\n";
    if(!prefix.empty()) {
        std::ifstream in(prefix);
        if(!in)throw std::runtime_error("Cannot read prefix "+prefix);
        for(std::string line;std::getline(in,line);) {
            line=line.substr(0,line.find('#'));
            std::istringstream row(line);std::string op;int n=0;unsigned pad=0;
            if(!(row>>op) || op!="run")continue;
            row>>n>>std::hex>>pad;
            for(int i=0;i<n && game.panel.screen!=Screen::result;++i)step(pad);
        }
        pilot.last=last;
        std::cerr<<"prefix ends ";game.report(std::cerr);
        route<<"# pilot continues at field "<<game.fields<<"\n";
    }
    while(game.fields<limit && game.panel.screen!=Screen::result) {
        const unsigned mask=pilot.field();
        pilot.last=mask;
        step(mask);
        if(trace && game.fields%(game.fields>=trace_from?100:2000)==0) {
            const auto g=pilot.plan();
            std::cerr<<"goal "<<g.target<<" task "<<int(g.task);
            if(g.target>=0) {const auto& a=game.scenario.actors.at(g.target);
                std::cerr<<" range "<<pilot.range(g.target)<<" at "<<a.position.x<<","<<a.position.y<<","<<a.position.z<<" class "<<a.actor_class
                         <<" scan "<<a.requires_scan<<a.target_classified<<a.identified<<" aimed "<<game.flight.aimed_actor<<" projections "<<game.flight.target_projections().size()
                         <<" blocked "<<pilot.blocked_line(game.flight.position,a.position,5000);}
            {const int h=pilot.nearest_hostile(300000);if(h>=0)std::cerr<<" threat "<<h<<" class "<<game.scenario.actors.at(h).actor_class<<" r "<<pilot.range(h)<<" hull "<<game.scenario.actors.at(h).hull;}
            if(mission==6 && fired(game.scenario,17)) {
                auto report_hull=[&](int id) {
                    const auto& a=pilot.actor(id);
                    std::cerr<<' '<<id<<'='<<(a.active?a.hull:-1);
                };
                if(fired(game.scenario,22)) {
                    std::cerr<<" escort";
                    for(int id:{8,9,17,18,19,21,22,23,24,25})report_hull(id);
                } else {
                    std::cerr<<" cargo";
                    for(int id:cargo_guards) {
                        report_hull(id);
                        const auto& a=pilot.actor(id);
                        if(a.active)std::cerr<<'@'<<int(a.position.x)<<','<<int(a.position.y)<<','<<int(a.position.z);
                    }
                }
            }
            if(game.fields>=trace_from)for(const auto& a:game.scenario.actors)if(a.active && a.id!=game.scenario.player_id && pilot.range(a.id)<60000)
                std::cerr<<" ["<<a.id<<" c"<<a.actor_class<<" h"<<a.hostile<<" t"<<a.target<<" o"<<a.order<<" s"<<a.side<<" hp"<<a.hull<<" r"<<int(pilot.range(a.id))<<"]";
            if(std::getenv("WOJ_PILOT_LIST"))for(const auto& a:game.scenario.actors)if(a.active && a.actor_class!=0)
                std::cerr<<" <"<<a.id<<" c"<<a.actor_class<<" s"<<a.side<<" h"<<a.hostile<<" hp"<<a.hull<<" t"<<a.target<<" o"<<a.order<<">";
            // WOJ_PILOT_WATCH=id,id,...: report those actors on each trace line.
            if(const char* watch=std::getenv("WOJ_PILOT_WATCH")) {
                std::istringstream ids(watch);
                for(std::string tok;std::getline(ids,tok,',');) {
                    const int id=std::stoi(tok);
                    const auto& a=pilot.actor(id);
                    std::cerr<<" {"<<id<<" m"<<a.model<<" c"<<a.actor_class<<" a"<<a.active<<" s"<<a.side<<" h"<<a.hostile<<" hp"<<a.hull<<"/"<<a.max_hull
                             <<" t"<<a.target<<" o"<<a.order<<" @"<<int(a.position.x)<<','<<int(a.position.y)<<','<<int(a.position.z)<<" r"<<int(pilot.range(id))<<" half"<<int(a.collision_half.x)<<","<<int(a.collision_half.y)<<","<<int(a.collision_half.z)<<" cc"<<std::hex<<a.collision_class<<std::dec<<" rad"<<int(a.radius)<<"}";
                }
            }
            std::cerr<<" region "<<game.panel.world_region<<" sec "<<game.flight.inventory.secondary<<" slots";
            for(int v:game.flight.inventory.slots)std::cerr<<' '<<v;
            std::cerr<<" | ";game.report(std::cerr);
        }
    }
    flush();
    // WOJ_PILOT_WATCH also lists the watched actors at the end (no --trace needed;
    // --trace's extra reports can perturb the simulation).
    if(const char* watch=std::getenv("WOJ_PILOT_WATCH")) {
        std::istringstream ids(watch);
        for(std::string tok;std::getline(ids,tok,',');) {
            const auto& a=game.scenario.actors.at(std::size_t(std::stoi(tok)));
            std::cerr<<"end "<<tok<<" active "<<a.active<<" class "<<a.actor_class<<" hull "<<a.hull<<" at "<<int(a.position.x)<<","<<int(a.position.y)<<","<<int(a.position.z)
                     <<" spawn "<<int(a.spawn.x)<<","<<int(a.spawn.y)<<","<<int(a.spawn.z)<<" vel "<<a.velocity.x<<","<<a.velocity.y<<","<<a.velocity.z<<" ground_mode "<<a.ground_mode<<" order "<<a.order<<"\n";
        }
    }
    if(const char* near=std::getenv("WOJ_PILOT_NEAR_END")) {
        // WOJ_PILOT_NEAR_END=r: active actors within r of the player when the run ends.
        const double r=std::atof(near);
        for(const auto& a:game.scenario.actors)if(a.active && a.id!=game.scenario.player_id && length(sub(a.position,game.flight.position))<r)
            std::cerr<<"near "<<a.id<<" class "<<a.actor_class<<" model "<<a.model<<" side "<<a.side<<" at "<<int(a.position.x)<<","<<int(a.position.y)<<","<<int(a.position.z)
                     <<" half "<<int(a.collision_half.x)<<","<<int(a.collision_half.y)<<","<<int(a.collision_half.z)<<" cc "<<std::hex<<a.collision_class<<std::dec<<" radius "<<int(a.radius)<<"\n";
    }
    if(const char* near=std::getenv("WOJ_PILOT_NEAR_END")) {
        const double r=std::atof(near);
        for(const auto& c:game.scenario.civilians.slots)if(c.road.active) {
            const auto p=flight_math::world_vec(c.road.position);
            if(length(sub(p,game.flight.position))<r)std::cerr<<"near civilian at "<<int(p.x)<<","<<int(p.y)<<","<<int(p.z)<<"\n";
        }
    }
    route<<"snap finish\n";
    game.report(std::cout);
    return game.scenario.result==MissionResult::success?0:1;
}
