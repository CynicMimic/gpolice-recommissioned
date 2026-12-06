// Hoop-course route authoring tool (docs/HOOP-ROUTES.md). A state-reading
// pilot for the timed hoop courses in Database Bonuses 11, 12 and 15. It
// produces ordinary PAL digital-pad fields: only Session::field() changes the
// game state, so the written pad replays identically with
// `./play --native --bonus N --replay PAD` (direct start, no briefing).
//
// Usage: woj-hoop-pilot ASSETS OUT.pad [--limit FIELDS] [--trace] [--dump]
// ASSETS is the bonus import directory that ./play prepared under
// .local/native-mission/. The pilot steers at the player's current waypoint,
// which the course script moves to the next open hoop. It aims at the side of
// that hoop's contact box facing the following hoop (WOJ_HOOP_AXIS=1 instead
// lines up on the hoop's axis). Knobs set in the environment are written to
// the route header.
#include "flight_geometry.hpp"
#include "mission_files.hpp"
#include "program.hpp"
#include "session.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <string_view>

using namespace woj::mission;
using namespace woj::mission::flight_math;

namespace {
// Tuning knobs for route experiments (recorded in the route header).
double knob(const char* name,double fallback){const char* v=std::getenv(name);return v&&*v?std::atof(v):fallback;}

// Pad bits (player_input.hpp).
constexpr unsigned CROSS=1,UP=16,DOWN=32,LEFT=64,RIGHT=128,TRIANGLE=512,L1=1024;

struct Pilot {
    Session& game;
    unsigned last=0;         // the previous field's pad
    std::map<int,int> next;  // hoop -> the hoop the script targets after it
    int lined_for=-1;      // hoop whose entry side has been chosen
    double side=1;         // +1/-1 along the hoop's axis

    // Each hoop event is "player touches hoop X" (test 7) and retargets the
    // player at the following hoop (action 4). Read that order from the script.
    void read_course(const std::filesystem::path& assets) {
        const auto program=decode_program(load_mission_files(assets).script);
        for(const auto& e:program.events) {
            if(e.test!=7 || e.args.size()<2)continue;
            for(const auto& a:e.actions)
                if(a.code==4 && a.args.size()>=2 && a.args[0]==e.args[0])next[e.args[1]]=a.args[1];
        }
    }

    // The touch contact counts anywhere on the hoop's box (its half extent
    // plus the craft's actor half), so aim at the part of the box that
    // faces the following hoop.
    Vec3 cut_point(int id) const {
        const auto& hoop=actor(id);
        const auto found=next.find(id);
        if(found==next.end() || found->second<0 || std::size_t(found->second)>=game.scenario.actors.size())return hoop.position;
        auto dir=sub(actor(found->second).position,hoop.position);
        const double len=length(dir);
        if(len<1)return hoop.position;
        dir=scale(dir,1/len);
        const double cut=std::max(0.,knob("WOJ_HOOP_CUT",4000));
        Vec3 p=hoop.position;
        const Vec3 limit{std::min(cut,hoop.collision_half.x*.8),std::min(cut,hoop.collision_half.y*.8),std::min(cut,hoop.collision_half.z*.8)};
        p.x+=std::clamp(dir.x*cut*2,-limit.x,limit.x);
        p.y+=std::clamp(dir.y*cut*2,-limit.y,limit.y);
        p.z+=std::clamp(dir.z*cut*2,-limit.z,limit.z);
        return p;
    }

    const MissionActor& actor(int id) const {return game.scenario.actors.at(std::size_t(id));}

    // A hoop's opening faces along its yaw. Approach a point on the axis in
    // front of it, then fly through the centre.
    Vec3 aim_point(int id) {
        const auto& hoop=actor(id);
        const Vec3 axis{std::sin(hoop.yaw),0,std::cos(hoop.yaw)};
        const auto from=sub(game.flight.position,hoop.position);
        if(lined_for!=id) {lined_for=id;side=(from.x*axis.x+from.z*axis.z)>=0?1:-1;}
        const double along=(from.x*axis.x+from.z*axis.z)*side;
        const double lead=knob("WOJ_HOOP_LEAD",6000);
        // Still well outside: aim at an entry point on the axis, closer as
        // the craft nears the plane, so the final approach is straight.
        if(along>lead*.5) {
            const double back=std::min(along*.6,lead*3);
            return add(hoop.position,scale(axis,side*back));
        }
        return add(hoop.position,scale(axis,-side*lead));
    }

    // The Corsair (Bonus 15, space) turns in its own frame: Left/Right yaw
    // about its up row (and bank automatically), Up/Down pitch about its side
    // row (CorsairMotion::update). Steer on the target's direction in that frame.
    unsigned corsair(Vec3 delta) const {
        const auto& b=game.flight.corsair.basis;
        auto row=[&](int r){return (b[r*3]*delta.x+b[r*3+1]*delta.y+b[r*3+2]*delta.z)/16384.;};
        const double side=row(0),up=row(1),ahead=row(2);
        const double yaw=std::atan2(side,ahead),pitch=std::atan2(up,std::hypot(side,ahead));
        const double dead=knob("WOJ_HOOP_DEAD",.02);
        unsigned mask=0;
        const double ys=knob("WOJ_HOOP_YAW_SIGN",1),ps=knob("WOJ_HOOP_PITCH_SIGN",-1);
        if(yaw*ys>dead)mask|=RIGHT;
        if(yaw*ys<-dead)mask|=LEFT;
        if(pitch*ps>dead)mask|=UP;
        if(pitch*ps<-dead)mask|=DOWN;
        const double off=std::hypot(yaw,pitch);
        const int forward=game.flight.corsair.local[2];
        const int cap=off>knob("WOJ_HOOP_TURN_OFF",.5)?int(knob("WOJ_HOOP_TURN_LOCAL",8000)):1<<30;
        if(off<knob("WOJ_HOOP_THRUST_OFF",.8) && forward<cap) {
            // A second press within 300 clocks of a release selects the
            // faster drive (mode 3, 190 rather than 150 per clock): tap
            // Cross off for one field, then hold it again.
            const int mode=game.flight.corsair.mode;
            const bool boost=knob("WOJ_HOOP_BOOST",1)>0;
            if(!(boost && mode==1 && (last&CROSS)))mask|=CROSS;
        } else if(forward>cap && knob("WOJ_HOOP_BRAKE",0)>0)mask|=TRIANGLE;
        return mask;
    }

    unsigned field() {
        // Event 67 completes the objective when the lap ends before the course
        // timer (event 3: 60, 45 or 160 s in Bonus 11, 12 or 15) has set flag 4.
        // Event 68 then ends the mission 15 seconds later unless the craft
        // starts another lap (event 4 cancels it), so keep clear of the start.
        const auto& fired=game.scenario.fired;
        const bool finished=std::find(fired.begin(),fired.end(),67)!=fired.end();
        const int way=game.scenario.waypointActor();
        if(way<0)return 0;
        const auto& ship=game.flight;
        Vec3 dest=knob("WOJ_HOOP_AXIS",0)>0?aim_point(way):cut_point(way);
        // Anticipation: once the current straight path crosses the hoop's
        // contact box (less a margin) within WOJ_HOOP_LOOK seconds, turn for
        // the following hoop already.
        const double look=knob("WOJ_HOOP_LOOK",0);
        if(look>0 && !finished && next.count(way) && next.at(way)>=0) {
            const auto& hoop=actor(way);
            const double margin=knob("WOJ_HOOP_MARGIN",3000),pad_half=knob("WOJ_HOOP_CRAFT_HALF",700);
            const Vec3 h=add(hoop.collision_half,{pad_half-margin,pad_half-margin,pad_half-margin});
            const auto p=sub(ship.position,hoop.position);
            const auto v=ship.velocity;
            double enter=-1e9,leave=1e9;
            const double pa[3]{p.x,p.y,p.z},va[3]{v.x,v.y,v.z},ha[3]{h.x,h.y,h.z};
            for(int i=0;i<3;++i) {
                if(std::abs(va[i])<1e-6) {if(std::abs(pa[i])>ha[i]){enter=1e9;break;}continue;}
                double a=(-ha[i]-pa[i])/va[i],b=(ha[i]-pa[i])/va[i];
                if(a>b)std::swap(a,b);
                enter=std::max(enter,a);leave=std::min(leave,b);
            }
            if(enter<=leave && leave>0 && enter<look)dest=cut_point(next.at(way));
        }
        if(finished) {
            // The waypoint is the start hoop again: keep clear of it.
            const auto away=sub(ship.position,actor(way).position);
            const double clear=length(away);
            // Brake (Triangle reverses, L1 hovers) and turn away from it.
            if(length(ship.velocity)<knob("WOJ_HOOP_STOP",4000) || clear>knob("WOJ_HOOP_CLEAR",120000))return 0;
            dest=add(ship.position,scale(away,50000/std::max(1.,clear)));
            dest.y=ship.position.y;
            const double turn_away=std::remainder(std::atan2(dest.x-ship.position.x,dest.z-ship.position.z)-ship.yaw,turn);
            return TRIANGLE|L1|(turn_away>0?RIGHT:LEFT);
        }
        const auto delta=sub(dest,ship.position);
        const double distance=length(delta);
        if(ship.inventory.vehicle==PlayerVehicle::corsair)return corsair(delta);
        const double yaw=std::remainder(std::atan2(delta.x,delta.z)-ship.yaw,turn);
        const double pitch=std::atan2(delta.y,std::hypot(delta.x,delta.z))-ship.pitch;
        const double steer=yaw-ship.roll*knob("WOJ_HOOP_ROLL",.63);
        unsigned mask=0;
        const double dead=knob("WOJ_HOOP_DEAD",.018);
        if(steer>dead)mask|=RIGHT;
        if(steer<-dead)mask|=LEFT;
        if(pitch>.01)mask|=DOWN;
        if(pitch<-.01)mask|=UP;
        const double speed=length(ship.velocity);
        const double limit=std::abs(yaw)>.35?knob("WOJ_HOOP_TURN_SPEED",20000):knob("WOJ_HOOP_SPEED",1e9);
        if(std::abs(yaw)<knob("WOJ_HOOP_THRUST_YAW",.65) && std::abs(pitch)<.55 && distance>1500 && speed<limit)mask|=CROSS;
        return mask;
    }
};
}

int main(int argc,char** argv) try {
    if(argc<3){std::cerr<<"Usage: woj-hoop-pilot ASSETS OUT.pad [--limit FIELDS] [--trace] [--dump]\n";return 2;}
    const std::filesystem::path assets=argv[1];
    unsigned limit=30000;bool trace=false,dump=false;
    for(int i=3;i<argc;++i) {
        const std::string a=argv[i];
        if(a=="--limit") {
            if(++i==argc)throw std::invalid_argument("--limit requires a positive field count");
            const std::string_view value=argv[i];
            const auto [end,error]=std::from_chars(value.data(),value.data()+value.size(),limit);
            if(error!=std::errc{} || end!=value.data()+value.size() || !limit)
                throw std::invalid_argument("--limit requires a positive field count");
        }
        else if(a=="--trace")trace=true;
        else if(a=="--dump")dump=true;
        else throw std::runtime_error("Unknown option "+a);
    }
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    // The direct `--replay` launch: no briefing, original view depth, high traffic, Normal.
    Session game(world,assets,audio,false,{},100000,woj::display::TrafficDensity::high,1);
    Pilot pilot{game};
    pilot.read_course(assets);
    if(dump) {
        for(const auto& a:game.scenario.actors)if(a.model)
            std::cout<<"actor "<<a.id<<" class "<<a.actor_class<<" model "<<a.model<<" active "<<a.active<<" at "<<int(a.position.x)<<","<<int(a.position.y)<<","<<int(a.position.z)
                     <<" yaw "<<a.yaw<<" half "<<int(a.collision_half.x)<<","<<int(a.collision_half.y)<<","<<int(a.collision_half.z)
                     <<" cc "<<std::hex<<a.collision_class<<std::dec<<" radius "<<int(a.radius)<<"\n";
        for(const auto& [from,to]:pilot.next)std::cout<<"next "<<from<<" -> "<<to<<"\n";
        game.report(std::cout);
        return 0;
    }
    std::ofstream route(argv[2]);
    route.exceptions(std::ios::badbit|std::ios::failbit);
    route<<"# European PAL SCES-01625 | Normal | "<<game.mission_title()<<" | woj-hoop-pilot direct-start route (docs/HOOP-ROUTES.md).\n";
    for(const char* k:{"WOJ_HOOP_LEAD","WOJ_HOOP_AXIS","WOJ_HOOP_CUT","WOJ_HOOP_ROLL","WOJ_HOOP_DEAD","WOJ_HOOP_TURN_SPEED","WOJ_HOOP_SPEED","WOJ_HOOP_THRUST_YAW","WOJ_HOOP_STOP","WOJ_HOOP_CLEAR","WOJ_HOOP_YAW_SIGN","WOJ_HOOP_PITCH_SIGN","WOJ_HOOP_TURN_OFF","WOJ_HOOP_TURN_LOCAL","WOJ_HOOP_THRUST_OFF","WOJ_HOOP_BRAKE","WOJ_HOOP_BOOST","WOJ_HOOP_LOOK","WOJ_HOOP_MARGIN","WOJ_HOOP_CRAFT_HALF"})
        if(std::getenv(k))route<<"# "<<k<<"="<<std::getenv(k)<<"\n";
    unsigned last=0,count=0;
    auto flush=[&]{if(count)route<<"run "<<count<<" "<<std::hex<<last<<std::dec<<"\n";count=0;};
    std::size_t seen=0;
    route<<"snap deployment\n";
    while(game.fields<limit && game.panel.screen!=Screen::result && game.scenario.success_request_clock<0) {
        const unsigned mask=pilot.field();
        pilot.last=mask;
        if(mask!=last)flush();
        last=mask;++count;game.field(mask);
        while(seen<game.scenario.fired.size()) {
            const int e=game.scenario.fired[seen++];
            flush();
            route<<"# field "<<game.fields<<" event "<<e<<" hull "<<game.flight.hull<<"\n";
            if(trace){std::cerr<<"event "<<e<<" ";game.report(std::cerr);}
        }
        if(trace && game.fields%250==0) {
            const int way=game.scenario.waypointActor();
            std::cerr<<"way "<<way;
            if(way>=0)std::cerr<<" range "<<int(length(sub(pilot.actor(way).position,game.flight.position)));
            std::cerr<<" speed "<<int(length(game.flight.velocity))<<" | ";game.report(std::cerr);
        }
    }
    flush();
    route<<"snap finish\n";
    // Match the launcher's neutral input after the last recorded field.
    while(game.fields<limit && game.scenario.success_request_clock>=0 && game.scenario.result==MissionResult::flying)
        game.field(0);
    game.report(std::cout);
    return game.scenario.result==MissionResult::success?0:1;
} catch(const std::exception& error) {
    std::cerr<<"woj-hoop-pilot: "<<error.what()<<'\n';
    return 2;
}
