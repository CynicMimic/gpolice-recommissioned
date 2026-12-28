#include "collision.hpp"
#include "steering.hpp"
#include "steering_duel.hpp"

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace woj::mission;
using namespace woj::mission::steering;

namespace {
struct Row {
    std::istringstream data;
    explicit Row(const std::string& line) : data(line) {}
    template<class T=int> T read() {
        T result{};
        if (!(data>>result)) throw std::runtime_error("incomplete fixture row");
        return result;
    }
    template<class T, std::size_t n> std::array<T,n> array() {
        std::array<T,n> values;
        for (auto& v : values) v=static_cast<T>(read());
        return values;
    }
    Vector vector() {return array<int,3>();}
    Motion motion() {
        Motion m;
        for (int* n : {&m.family,&m.mass,&m.drag,&m.cruise,&m.maximum,&m.requested,&m.interval,
                       &m.yaw_rate,&m.pitch_rate,&m.bank_rate}) *n=read();
        m.impulse=vector();
        m.random_force=vector();
        m.avoidance_force=vector();
        m.acceleration=vector();
        for (int* n : {&m.turn_ticks,&m.turn_limit,&m.pitch,&m.bank,&m.yaw,&m.braking_speed,
                       &m.top_speed,&m.obstacles,&m.probe_countdown,&m.period}) *n=read();
        m.velocity=vector();
        return m;
    }
};
template<class T> void expect(const T& actual,const T& expected,const char* member) {
    if (actual!=expected) throw std::runtime_error(member);
}
void motion_case(Row& row,const SteeringTables& t) {
    row.read(); // actor ID
    auto routine=row.read<unsigned>();
    Target target{row.read(),row.read(),row.read(),row.read(),row.read()};
    int level=row.read();
    auto seed=row.read<unsigned>();
    Motion m=row.motion(),expected=row.motion();
    Matrix rotation;
    if (routine==0x800826a4u) rotation=aircraft(t,m,target,seed);
    else if (routine==0x800835fcu) rotation=transport(t,m,target,level);
    else throw std::runtime_error("unknown motion callback");
    expect(rotation,row.array<std::int16_t,9>(),"orientation");
    expect(m.velocity,expected.velocity,"velocity");
    expect(m.impulse,expected.impulse,"impulse");
    expect(m.avoidance_force,expected.avoidance_force,"avoidance force");
    expect(m.random_force,expected.random_force,"random force");
    expect(m.acceleration,expected.acceleration,"acceleration");
    expect(m.pitch,expected.pitch,"pitch");
    expect(m.bank,expected.bank,"bank");
    expect(m.yaw,expected.yaw,"yaw");
    expect(m.top_speed,expected.top_speed,"peak speed");
    expect(m.braking_speed,expected.braking_speed,"braking speed");
    expect(m.period,expected.period,"callback period");
}
int avoidance_case(Row& row,const SteeringTables& t,const CollisionData& city) {
    row.read(); // actor ID
    int region=row.read();
    auto position=row.vector();
    auto orientation=row.array<std::int16_t,9>();
    auto m=row.motion();
    Avoidance audit;
    const int prediction=avoidance(t,m,orientation,position,city,region,&audit);
    expect(prediction,row.read(),"course mask");
    if (row.read()) {
        expect(audit.lo,row.vector(),"minimum query corner");
        expect(audit.hi,row.vector(),"maximum query corner");
    }
    const int routes=row.read();
    if (routes!=0 && routes!=5) throw std::runtime_error("unexpected course count");
    for (int i=0;i<routes;++i) expect(audit.costs[i],row.read<unsigned>(),"course cost");
    for (int i=0;i<routes;++i)
        for (auto& point : audit.paths[i]) expect(point,row.vector(),"predicted course position");
    return routes;
}
DuelPilot pilot(Row& row) {
    DuelPilot p;
    for (int* n : {&p.role,&p.skill,&p.state,&p.deadline,&p.hull,&p.prior_hull,&p.cruise,
                   &p.maximum,&p.period}) *n=row.read();
    p.position=row.vector();p.velocity=row.vector();
    p.orientation=row.array<std::int16_t,9>();
    p.destination=row.vector();
    return p;
}
void impact_case(Row& row,const CollisionData& world) {
    row.read(); // original actor ID
    const int elapsed=row.read();
    auto start=row.vector();const auto velocity=row.vector(),half=row.vector();
    for (int i=0;i<3;++i) start[i]-=velocity[i]*elapsed;
    const auto hit=world.sweep(0,start,velocity,elapsed*2,half,false);
    expect(hit.tick,elapsed,"original aircraft crash impact tick");
    expect(hit.kind,1,"new impact");
}
void orbital_view_case(Row& row) {
    const auto position=row.vector();
    OrbitalView view;
    view.eye=row.vector();view.projection=row.array<std::int16_t,9>();
    const int radius=row.read();
    expect(view.transverse(radius),row.read(),"orbital transverse radius");
    view.depth_scale=row.read();view.far_depth=row.read();
    const int expected=row.read(),depth=row.read();
    int cached=481516;
    expect(view.classify(position,radius,cached),expected,"orbital frustum range");
    expect(cached,expected?(depth==0?1:depth):481516,"orbital visible depth");
}
void disabled_case(Row& row) {
    auto velocity=row.vector();
    brake_disabled(velocity,row.vector());
    expect(velocity,row.vector(),"disabled aircraft velocity");
}
void crash_case(Row& row,const SteeringTables& tables) {
    Crash c;
    c.previous_field=row.read();c.last_spin=row.read();
    const int now=row.read(),visible=row.read();
    c.gravity=row.read();c.angles=row.vector();c.rates=row.vector();
    auto velocity=row.vector();auto rotation=row.array<std::int16_t,9>();
    step_crash(tables,c,now,visible,velocity,rotation);
    expect(c.angles,row.vector(),"crash angles");
    expect(velocity,row.vector(),"crash gravity");
    expect(rotation,row.array<std::int16_t,9>(),"crash Q14 transform");
    expect(int(c.gravity),row.read(),"crash terminal speed");
    expect(c.previous_field,row.read(),"crash field clock");
    expect(c.last_spin,row.read(),"crash rotation clock");
}
void crash_start_case(Row& row) {
    row.read();
    const int now=row.read();auto seed=row.read<unsigned>();const int role=row.read();
    auto angles=row.vector();std::swap(angles[1],angles[2]);row.vector();
    Crash c;start_crash(c,role,0,now,false,angles,seed);
    expect(seed,row.read<unsigned>(),"crash initial rng");
    expect(c.next_puff,row.read(),"crash initial smoke clock");
    expect(0,row.read(),"crash smoke counter");
    expect(c.smoke_mode,row.read(),"crash smoke type");
    expect(27,row.read(),"crash command state");
    for(int i=0;i<3;++i) {
        expect(c.angles[i],row.read(),"crash initial attitude");
        expect(c.rates[i],row.read(),"crash initial angular velocity");
    }
}
void driving_case(Row& row,const SteeringTables& tables) {
    row.read(); // actor
    const int target_speed=row.read(),command=row.read();
    RoadDriver d;
    d.heading=row.read();d.action=row.read();d.remaining=row.read();d.speed=row.read();d.cruise=row.read();
    d.clearance=row.read();d.position=row.vector();
    const auto target=row.vector();
    d.endpoint=row.vector();
    expect(d.plan(tables,0,target,target_speed,command==6?RoadOrder::attack:RoadOrder::move),true,"road continuation");
    expect(d.heading,row.read(),"lane heading");
    expect(d.action,row.read(),"lane action");
    expect(d.remaining,row.read(),"lane phase");
    expect(d.speed,row.read(),"road speed demand");
    expect(d.interval,row.read(),"lane travel time");
    expect(d.velocity,row.vector(),"road velocity");
    expect(d.endpoint,row.vector(),"lane control point");
}
void road_turn_case(Row& row,const SteeringTables& tables) {
    RoadDriver d;
    d.action=row.read();d.heading=row.read();d.remaining=row.read();d.speed=row.read();d.cruise=row.read();
    d.endpoint=row.vector();
    auto next=row.vector();
    if (!d.sample(tables,next)) throw std::runtime_error("unimplemented road interpolator");
    expect(next,row.vector(),"road sample point");
    expect(d.endpoint,row.vector(),"road sample endpoint");
    expect(d.yaw,row.read(),"road sample heading");
    expect(d.remaining,row.read(),"road sample countdown");
    expect(d.speed,row.read(),"road sample demand");
}
void lane_case(Row& row,const RoadMap& roads) {
    const auto p=row.vector(),dest=row.vector();
    const int heading=row.read(),slope=row.read(),desired=RoadMap::target_direction(dest,p);
    expect(desired,row.read(),"preferred headings");
    const auto choice=roads.course(0,p,desired,heading);
    expect(choice.surface.tile,row.read(),"road surface");
    expect(choice.surface.rotation,row.read(),"road orientation");
    expect(choice.surface.height,row.read(),"road elevation");
    expect(choice.descriptor,row.read(),"lane exit");
    expect(int(choice.missing),row.read(),"missing exit");
    expect(RoadMap::exit_heading(choice.descriptor),row.read(),"outbound heading");
    expect(roads.advance(0,p,choice.descriptor,slope),row.vector(),"lane endpoint");
}
void roadgun_case(Row& row,const SteeringTables& t) {
    Guns rider;
    rider.profile=0x50009;
    rider.mounts[0]=0x1022;
    rider.skill=row.read();
    unsigned seed=row.read<unsigned>();
    rider.ready_at=row.read();
    const int now=row.read();
    unsigned spent=row.read<unsigned>();
    const bool visible=row.read(),shot_ok=row.read();
    const auto position=row.vector(),target=row.vector();
    const auto orientation=row.array<std::int16_t,9>();
    bool tested=false,emitted=false;
    const unsigned mask=road_fire(t,rider,position,orientation,target,now,spent,seed,
        [&]{tested=true;return visible;},[&](const GunRequest& req) {
            emitted=true;
            expect(req.descriptor,0x1022u,"road muzzle descriptor");
            expect(req.aimed,true,"road muzzle aims");
            return shot_ok;
        });
    expect(tested,row.read()!=0,"road LOS call");
    expect(emitted,row.read()!=0,"road gun call");
    expect(mask,row.read<unsigned>(),"road spent mask");
    expect(rider.ready_at,row.read(),"road cooldown");
    expect(seed,row.read<unsigned>(),"road RNG");
}
void orbital_case(Row& row,const SteeringTables& t) {
    auto delta=row.vector(),drift=row.vector();
    auto seed=row.read<unsigned>();
    Actor actor;
    actor.orientation=row.array<std::int16_t,9>();
    actor.motion=row.motion();
    const auto expected=row.motion();
    fly_toward(actor,t,delta,false,nullptr,0,seed,&drift);
    const auto& m=actor.motion;
    expect(m.velocity,expected.velocity,"orbital velocity");
    expect(m.acceleration,expected.acceleration,"orbital acceleration");
    expect(m.random_force,expected.random_force,"orbital force");
    expect(m.pitch,expected.pitch,"orbital pitch");
    expect(m.yaw,expected.yaw,"orbital yaw");
    expect(m.bank,expected.bank,"orbital bank");
    expect(m.turn_ticks,expected.turn_ticks,"orbital turn ticks");
    expect(m.turn_limit,expected.turn_limit,"orbital turn limit");
    expect(actor.orientation,row.array<std::int16_t,9>(),"orbital rotation");
    expect(seed,row.read<unsigned>(),"orbital RNG");
}
void tow_case(Row& row) {
    Actor actor;
    actor.type=row.read();
    int parent=row.read();
    auto seed=row.read<unsigned>();
    actor.position=row.vector();
    auto destination=row.vector();
    auto orientation=row.array<std::int16_t,9>();
    expect(can_attach(actor.type,parent),true,"cargo parent");
    tow(actor,destination,orientation,parent,seed);
    expect(actor.motion.velocity,row.vector(),"tow impulse");
    expect(actor.orientation,row.array<std::int16_t,9>(),"tow orientation");
    expect(seed,row.read<unsigned>(),"tow RNG");
}
void landing_case(Row& row,const SteeringTables& t) {
    Motion m;
    m.period=row.read();m.interval=row.read();m.requested=row.read();
    auto delta=row.vector();
    m.velocity=row.vector();m.landing_steps=row.vector();m.landing_acceleration=row.vector();
    m.yaw=row.read();m.pitch=row.read();m.bank=row.read();
    Target plan;
    expect(landing_order(t,m,delta,plan),row.read()!=0,"landing completed");
    expect(plan.yaw,row.read(),"landing yaw");expect(plan.pitch,row.read(),"landing pitch");
    expect(plan.speed,row.read(),"landing speed");expect(plan.mode,row.read(),"landing mode");
    expect(m.requested,row.read(),"landing phase");
    expect(m.velocity,row.vector(),"landing velocity");
    expect(m.landing_steps,row.vector(),"landing stops");
    expect(m.landing_acceleration,row.vector(),"landing deceleration");
    expect(m.pitch,row.read(),"landing attitude pitch");expect(m.bank,row.read(),"landing bank");
}
void neighbor_case(Row& row,const SteeringTables& t) {
    int role=row.read(),cruise=row.read();
    auto position=row.vector(),nose=row.vector(),player=row.vector();
    std::vector<Neighbor> bodies;
    if (role!=3) bodies.push_back({player,false,true,4});
    int n=row.read();
    for(int i=0;i<n;++i) {
        int tag=row.read();bool self=row.read()!=0;
        bodies.push_back({row.vector(),self,false,tag});
    }
    expect(separation(t,role,position,nose,cruise,bodies),row.vector(),"neighbour repulsion");
}
void muzzle_case(Row& row,const SteeringTables& t) {
    const int hierarchy=row.read(),slot=row.read(),skill=row.read();
    unsigned gun=row.read<unsigned>();
    const bool aimed=row.read()!=0;
    auto seed=row.read<unsigned>();
    auto target=row.vector(),position=row.vector(),fraction=row.vector();
    auto orientation=row.array<std::int16_t,9>();
    const auto& mount=t.mounts.at({hierarchy,slot});
    const int error=next_random(seed)%300-150;
    auto shot=muzzle_round(t,mount,{slot,skill,error,gun,aimed},position,fraction,orientation,target,seed);
    expect(shot.origin,row.vector(),"world muzzle");
    expect(shot.direction,row.vector(),"projectile direction");
}
void gun_case(Row& row,const SteeringTables& t) {
    row.read(); // original actor ID
    int clock=row.read();
    Guns g;
    g.skill=row.read();g.ready_at=row.read();g.next_mount=row.read();
    auto spent=row.read<unsigned>();
    g.role=row.read();g.profile=row.read<unsigned>();
    unsigned seed=row.read<unsigned>();
    auto origin=row.vector(),target=row.vector();
    auto frame=row.array<std::int16_t,9>();
    int slots=row.read();
    for (int i=0;i<slots;++i) g.mounts.at(i)=row.read<unsigned>();
    int los=row.read(),expected_count=row.read(),queries=0,shots=0;
    const auto fired=fire_guns(t,g,origin,frame,target,clock,spent,[&]() -> unsigned& {return seed;},
        [&]() {++queries;return los==1;},
        [&](const GunRequest& ask) {
            ++shots;
            expect(ask.skill,row.read(),"gun skill");
            expect(ask.descriptor,row.read<unsigned>(),"gun port");
            expect(ask.aimed,row.read()!=0,"gun aiming");
            return row.read()!=0;
        });
    expect(queries,los<0?0:1,"gun line-of-sight branch");
    expect(shots,expected_count,"gun requests");
    expect(fired,row.read<unsigned>(),"guns fired");
    expect(g.next_mount,row.read(),"next gun");
    expect(g.ready_at,row.read(),"next gun time");
    expect(seed,row.read<unsigned>(),"gun RNG");
}
void escort_case(Row& row,const SteeringTables& t,int slot,bool team=false) {
    auto seed=row.read<unsigned>();
    int state=row.read();
    EscortTarget target;
    target.team_formation=team;
    target.waypoint=row.read()!=0;target.active=row.read()!=0;
    target.role=row.read();target.placement_class=row.read();target.radius=row.read();
    auto position=row.vector();
    target.position=row.vector();
    auto offset=row.vector();
    int maximum=row.read();
    auto action=escort(t,state,offset,slot,seed,position,maximum,target);
    expect(state,row.read(),"escort state");
    expect(slot,row.read(),"formation slot");
    expect(seed,row.read<unsigned>(),"formation RNG");
    expect(offset,row.vector(),"formation offset");
    expect(action.move,row.read()!=0,"escort motion branch");
    if (action.move) {
        expect(action.speed,row.read(),"escort speed");
        expect(action.point,row.vector(),"escort destination");
    }
}
void duel_case(Row& row,const SteeringTables& t) {
    int clock=row.read();
    row.read();row.read(); // actor IDs
    bool mutual=row.read()!=0;
    int target_command=row.read(),lead=row.read();
    auto seed=row.read<unsigned>();
    auto self=pilot(row), target=pilot(row);
    target.command=target_command;
    auto action=duel(t,self,target,mutual,clock,lead,seed);
    for (const auto& p : {self,target}) {
        expect(p.state,row.read(),"attack state");
        expect(p.deadline,row.read(),"attack timer");
        expect(p.prior_hull,row.read(),"attack saved hull");
        expect(p.cruise,row.read(),"attack cruise demand");
    }
    int expected=row.read();
    expect(int(action.route),expected,"attack route");
    if (expected) expect(action.point,row.vector(),"attack destination");
}
void point_case(Row& row,const SteeringTables& t) {
    row.read(); // actor ID
    int special=row.read();
    row.read<unsigned>(); // original placement flags
    auto seed=row.read<unsigned>();
    auto delta=row.vector();
    Motion m=row.motion();
    Target prediction;
    if (!special) prediction=point_target(t,m,delta,seed);
    else if (!departure_order(m,special,prediction,seed)) throw std::runtime_error("unknown maneuver");
    expect(prediction.yaw,row.read(),"requested yaw");
    expect(prediction.pitch,row.read(),"requested pitch");
    expect(prediction.speed,row.read(),"requested speed");
    expect(prediction.mode,row.read(),"maneuver mode");
    expect(seed,row.read<unsigned>(),"decision RNG");
    expect(m.turn_ticks,row.read(),"turn timer");
    expect(m.turn_limit,row.read(),"turn time limit");
}
void camera_case(Row& row) {
    auto matrix=row.array<std::int16_t,9>();
    auto scales=row.vector();
    auto view=projected_view({},matrix,scales,110000,0);
    expect(view.projection,row.array<std::int16_t,9>(),"scaled Q12 camera");
}
void view_case(Row& row) {
    auto center=row.vector();
    View view;
    view.eye=row.vector();
    view.projection=row.array<std::int16_t,9>();
    int radius=row.read(), transverse=row.read();
    view.depth_scale=row.read();
    view.far_depth=row.read();
    view.extended_depth=row.read();
    expect(view.classify(center,radius,transverse),row.read(),"frustum classification");
}
}
int main(int argc,char** argv) {
    if (argc!=4) {std::cerr<<"Usage: steering-test STEERING.BIN CITY.BIN STORY7-CITY.BIN < TRACE\n";return 2;}
    auto tables=load_steering_tables(argv[1]);
    auto city=load_collision(argv[2]);
    const auto crash_city=load_collision(argv[3]);
    int orbital_views=0, impacts=0, crashes=0, crash_starts=0, drives=0, turns=0, lanes=0, roadguns=0, orbital=0, tows=0, motions=0, probes=0, removals=0, paths=0, views=0, plans=0, duels=0, escorts=0, guns=0, neighbors=0, landings=0, muzzles=0, cameras=0, failures=0, field=0;
    std::string line,tag;
    int disabled_calls=0,team_formations=0;
    while (std::getline(std::cin,line)) {
        Row row(line);
        try {
            tag=row.read<std::string>();
            field=row.read();
            if (tag=="motion") {++motions;motion_case(row,tables);}
            else if (tag=="avoid") {++probes;paths+=avoidance_case(row,tables,city);}
            else if (tag=="camera") {++cameras;camera_case(row);}
            else if (tag=="muzzle") {++muzzles;muzzle_case(row,tables);}
            else if (tag=="impact") {++impacts;impact_case(row,crash_city);}
            else if (tag=="crash") {++crashes;crash_case(row,tables);}
            else if (tag=="crashstart") {++crash_starts;crash_start_case(row);}
            else if (tag=="road") {++drives;driving_case(row,tables);}
            else if (tag=="turn") {++turns;road_turn_case(row,tables);}
            else if (tag=="lane") {++lanes;lane_case(row,tables.roads);}
            else if (tag=="roadgun") {++roadguns;roadgun_case(row,tables);}
            else if (tag=="orbit") {++orbital;orbital_case(row,tables);}
            else if (tag=="spaceview") {++orbital_views;orbital_view_case(row);}
            else if (tag=="disabled") {++disabled_calls;disabled_case(row);}
            else if (tag=="tow") {++tows;tow_case(row);}
            else if (tag=="land") {++landings;landing_case(row,tables);}
            else if (tag=="neighbors") {++neighbors;neighbor_case(row,tables);}
            else if (tag=="gun") {++guns;gun_case(row,tables);}
            else if (tag=="escort") {++escorts;escort_case(row,tables,field);}
            else if (tag=="teamformation") {++team_formations;escort_case(row,tables,field,true);}
            else if (tag=="duel") {++duels;duel_case(row,tables);}
            else if (tag=="plan") {++plans;point_case(row,tables);}
            else if (tag=="view") {++views;view_case(row);}
            else if (tag=="remove") {
                ++removals;
                const auto key=row.read<unsigned>();
                const CollisionVector position{int((key & 65535)*128),0,int((key>>16)*128)};
                city.set_removed(0,5528,position,true);
            } else throw std::runtime_error("unexpected fixture record");
            std::string extra;
            if (row.data>>extra) throw std::runtime_error("unused fixture values");
        } catch (const std::exception& e) {
            if (++failures<=8) std::cerr<<"Field "<<field<<" "<<tag<<": "<<e.what()<<"\n";
        }
    }
    std::cout<<team_formations<<" team formations, "<<disabled_calls<<" disabled aircraft callbacks, "<<orbital_views<<" orbital frustum checks, "<<motions<<" movements, "<<probes<<" avoidance callbacks, "<<paths
             <<" courses, "<<impacts<<" crash impacts, "<<crash_starts<<" crash orders, "<<crashes<<" crash physics updates, "<<drives<<" road callbacks, "<<turns<<" road turn samples, "<<lanes<<" road lanes, "<<roadguns<<" bike gun checks, "<<orbital<<" orbital points, "<<muzzles<<" muzzle transforms, "<<tows<<" cargo links, "<<landings<<" landing updates, "<<neighbors<<" peer groups, "<<guns<<" gun checks, "<<escorts<<" escort orders, "<<duels<<" duel orders, "<<plans<<" plans, "<<cameras<<" cameras, "<<views<<" frustum tests, "<<removals<<" scenery replacements, "
             <<failures<<" mismatches\n";
    return failures || !disabled_calls || !orbital_views || !impacts || !crashes || !crash_starts || !drives || !turns || !lanes || !roadguns || !orbital || !motions || !probes || !paths || !muzzles || !tows || !landings || !neighbors ||
           !guns || !escorts || !duels || !plans || !cameras || !views || !removals;
}
