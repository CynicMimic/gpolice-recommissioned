// The original rejected draws in Final Assault preserve loader or staging depth.
#include "session.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

using namespace woj::mission;

static void require(bool ok,const char* detail) {
    if(!ok)throw std::runtime_error(detail);
}

namespace woj::mission {
struct SpaceDustProbe {
    // One line per draw. Supply the original incoming shared state each time,
    // but retain the whole particle pool between draws on the same route.
    static void clouds(const std::filesystem::path& path) {
        const auto tables=load_steering_tables(path/"steering.bin");
        SpaceDust cloud;
        std::string route,previous;
        int cases=0,expected=0,index;
        while(std::cin>>route) {
            CorsairMotion::Matrix basis;
            DustMotion motion;
            unsigned seed;
            Vec3 eye;
            require(bool(std::cin>>index>>motion.clock>>motion.forward>>motion.velocity[2]>>seed),
                    "incomplete cloud header");
            if(route!=previous) {
                cloud=SpaceDust{};
                expected=0;
                previous=route;
            }
            require(index==expected++,"cloud draw out of sequence");
            for(auto& component:basis)require(bool(std::cin>>component),"incomplete cloud matrix");
            require(bool(std::cin>>eye.x>>eye.y>>eye.z),"incomplete eye");
            motion.basis=&basis;
            cloud.advance(tables,eye,0,0,0,seed,motion);
            require(cloud.count()==50,"incomplete dust cloud");
            for(std::size_t i=0;i<cloud.count();++i) {
                int slot,x,y;
                require(bool(std::cin>>slot>>x>>y),"incomplete dust pixel");
                const auto& pixel=cloud.pixels_[i];
                require(slot==cloud.drawn_slots()[i] && x==pixel.x && y==pixel.y,"cloud slot or pixel");
            }
            ++cases;
        }
        require(cases>0 && std::cin.eof(),"expected cloud records");
        std::cout<<"PASS "<<cases<<" draws, "<<cases*50<<" orbital slots and pixels\n";
    }

    static void controls(const SteeringTables& tables) {
        SpaceDust cloud;
        unsigned seed=3015478304u;
        cloud.advance(tables,{},0,0,0,seed,{10507,{}});
        const DustMotion drift{10541,{0,0,2000}};
        const auto start=cloud.particles_[0].position.z;
        cloud.advance(tables,{},0,0,0,seed,drift);
        const auto& p=cloud.particles_[0];
        require(p.position.z==start+265 && p.fraction[2]==160,"age of existing particle");
        require(p.clock==10541 && cloud.particles_[199].clock==10507,"untouched particle clock");
        cloud.reproject({},0,0,0);
        require(p.position.z==start+265 && p.clock==10541,"presentation moved dust");
        // Signed Q8, a repeated timestamp, wrap, and fractional carry on all axes.
        SpaceDust::Particle slot;
        slot.clock=0xffffffffu;
        slot.move({0,{100,-1,6000}});
        slot.move({0,{100,-1,6000}});
        slot.move({2,{100,-1,6000}});
        require(slot.position.x==1 && slot.position.y==-1 && slot.position.z==70 &&
                slot.fraction==std::array<std::uint8_t,3>{44,253,80},"signed dust movement");
        SpaceDust::Pixel pixel{};
        // S26 at 10575. Two edges give different results at negative surge.
        require(SpaceDust::project({-15597,24288,32442},-1074,pixel) &&
                pixel.x==135 && pixel.y==-59,"reverse top edge");
        require(!SpaceDust::project({-15597,24288,32442},0,pixel),"stationary top edge");
        require(!SpaceDust::project({9928,-27302,37845},-1074,pixel) &&
                pixel.x==321 && pixel.y==309,"reverse bottom edge");
        require(!SpaceDust::project({0,0,-8},1,pixel),"forward negative depth");
        require(SpaceDust::project({0,0,-8},0,pixel),"stationary negative depth");
    }

    static void projection() {
        int speed,x,y,kept,cases=0;
        CorsairMotion::Vector view;
        while(std::cin>>speed) {
            require(bool(std::cin>>view[0]>>view[1]>>view[2]>>x>>y>>kept),"invalid projection row");
            for(int v:view)require(v>=-50100 && v<=50100,"unbounded projection input");
            SpaceDust::Pixel pixel{};
            bool result=SpaceDust::project(view,speed,pixel);
            require(pixel.x==x && pixel.y==y && int(result)==kept,"orbital dust projection");
            ++cases;
        }
        require(cases>0 && std::cin.eof(),"expected projection rows");
        std::cout<<"PASS "<<cases<<" orbital dust projections\n";
    }

    static void replay() {
        int cases=0;
        SpaceDust::Particle p;
        DustMotion d;
        while(std::cin>>p.clock) {
            int x,y,z;
            std::array<int,3> before,after;
            require(bool(std::cin>>d.clock>>d.velocity[0]>>d.velocity[1]>>d.velocity[2]
                         >>p.position.x>>p.position.y>>p.position.z>>before[0]>>before[1]>>before[2]
                         >>x>>y>>z>>after[0]>>after[1]>>after[2]),"invalid dust movement");
            for(int k=0;k<3;++k)p.fraction[k]=std::uint8_t(before[k]);
            p.move(d);
            require(p.clock==d.clock && p.position.x==x && p.position.y==y && p.position.z==z,
                    "dust position");
            for(int k=0;k<3;++k)require(p.fraction[k]==std::uint8_t(after[k]),"dust carry");
            ++cases;
        }
        require(cases>0 && std::cin.eof(),"expected drift records");
        std::cout<<"PASS "<<cases<<" orbital particle updates\n";
    }
};
}

static void spacing() {
    steering::OrbitalTiming orbit;
    orbit.player={1000000,0,0};
    for(auto [depth,interval]:std::array<std::pair<int,int>,5>{{
        {0,600},{4000000,1800},{-4000001,3600},{8000001,3600},
        {std::numeric_limits<int>::min(),3600}}}) {
        steering::Actor actor{};
        actor.visible=false;
        actor.visible_depth=depth;
        steering::run_clock(actor,0,[](int){},&orbit);
        require(actor.next_callback==interval,"offscreen clock multiplier");
    }
}

static void dispatch(int due,int previous,int visible,int depth,int family,
                     steering::Vector delta,int period,int next) {
    steering::OrbitalView view;
    view.published_clock=previous;
    steering::OrbitalTiming orbit;
    orbit.view=&view;
    orbit.player=delta;
    steering::Actor actor{};
    actor.next_callback=actor.last_clock=due;
    actor.visible=visible;
    actor.visible_depth=depth;
    actor.motion.family=family;
    int calls=0;
    steering::run_clock(actor,due+17,[&](int when) {
        require(when==due,"changed callback deadline");
        ++calls;
    },&orbit);
    require(calls==1 && actor.motion.period==period && actor.motion.interval==period*100,
            "changed motion period");
    require(actor.next_callback==next,"orbital reschedule");
}

static void slow_frames() {
    dispatch(147,100,0,0,1,{},3,447);
    dispatch(148,100,0,0,1,{},3,3148);
    dispatch(162,100,1,300001,1,{},1,262);
    dispatch(163,100,1,300000,1,{},1,263);
    dispatch(163,100,1,-300001,1,{},1,1163);
    dispatch(100,100,0,0,1,{},3,400);
    dispatch(99,100,0,0,1,{},3,399);
}

// Feed the state on either side of 800c7750 and the indices passed
// to 800c7ff8 on the first draw. No private assets enter the fixture.
static void dust(const std::filesystem::path& path) {
    const auto tables=load_steering_tables(path/"steering.bin");
    SpaceDustProbe::controls(tables);
    unsigned seed,after;
    int cases=0;
    while(std::cin>>seed) {
        require(bool(std::cin>>after),"missing final dust state");
        SpaceDust cloud;
        cloud.advance(tables,{},0,0,0,seed);
        require(cloud.count()==50 && seed==after,"initial dust random sequence");
        for(int slot:cloud.drawn_slots()) {
            int expected;
            require(bool(std::cin>>expected) && slot==expected,"first dust slot mismatch");
        }
        ++cases;
    }
    require(cases>0 && std::cin.eof(),"expected dust records");
    std::cout<<"PASS "<<cases<<" initial clouds, "<<cases*50<<" visible dust slots\n";
}

int main(int argc,char** argv) try {
    if(argc==3 && std::string_view(argv[1])=="--dust-clouds") {
        SpaceDustProbe::clouds(argv[2]);
        return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--dust-projection") {
        SpaceDustProbe::projection();
        return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--drift") {
        SpaceDustProbe::replay();
        return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--dust") {
        dust(argv[2]);
        return 0;
    }
    if(argc!=2)throw std::runtime_error("Usage: woj-orbital-entry-check S30 | --callbacks | --dust S30 | --drift | --dust-projection | --dust-clouds S30");
    if(std::string_view(argv[1])=="--callbacks") {
        int due,previous,visible,depth,family,period,next,cases=0;
        steering::Vector delta;
        while(std::cin>>due) {
            if(!(std::cin>>previous>>visible>>depth>>family>>delta[0]>>delta[1]>>delta[2]>>period>>next))
                throw std::runtime_error("invalid callback record");
            try { dispatch(due,previous,visible,depth,family,delta,period,next); }
            catch(...) {std::cerr<<"row "<<cases+1<<" due "<<due<<'\n';throw;}
            ++cases;
        }
        require(cases>0 && std::cin.eof(),"expected callback records");
        std::cout<<"PASS "<<cases<<" orbital schedules\n";
        return 0;
    }
    slow_frames();
    if(SDL_Init(SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    const std::filesystem::path path=argv[1];
    auto world=load_world(path/"world.bin");
    MissionAudio audio(path/"audio");
    Session session(world,path,audio,false,{},100000,woj::display::TrafficDensity::high,1,true);
    session.set_civilian_collisions(false);
    auto& g=session.scenario;
    std::array<unsigned,1211> states{};
    for(int pass=0;pass<2;++pass) {
        if(pass)session.restart();
        auto& display=session.panel.space_dust;
        if(pass){display.set_horizontal_extent(16./9.*.75);display.set_fov(1.2);}
        require(!display.count(),"dust retained before entry");
        int field=0;
        auto step=[&] {
            session.field(0);
            ++field;
            if(!pass)states.at(field)=g.randomState();
            else require(states.at(field)==g.randomState(),"presentation changed gameplay state");
        };
        step();
        auto pilot=[&](int id)->const steering::Actor& {return g.actors.at(id).steering;};
        for(int id:{6,7,8,9,10})
            require(std::abs(std::int64_t(pilot(id).visible_depth))>8000000,"first drawable slab");
        auto fired=[&](int id){return std::count(g.fired.begin(),g.fired.end(),id);};
        while(g.source_clock()<10500 && field<540) {
            require(!display.count(),"early dust");
            step();
        }
        require(display.count()==50 && g.randomState()==3875567598u && !fired(2),"first dust before E2");
        session.field(8);session.field(0);session.field(8);
        require(g.randomState()==3875567598u,"dust advanced while paused");
        while(!fired(2) && field<540)step();
        require(fired(2)==1,"missing entry handover");
        require(g.randomState()==91771917u,"recycled dust after E2");
        // Observed large-depth slots in original appearance order. The other
        // four use unit spacing. Do not assume an exact first random deadline.
        std::array<int,13> first{};
        for(int id=28;id<=40;++id) {
            const auto& a=pilot(id);
            const bool far=id!=29 && id!=31 && id!=35 && id!=37;
            require((std::abs(std::int64_t(a.visible_depth))>8000000)==far,"second drawable slab");
            first[id-28]=a.next_callback;
        }
        // PAL pilot 34 follows 33 to the same waypoint. Compare at the
        // pilot deadlines, independent of which field dispatches each call.
        const std::array<steering::Vector,4> published{{
            {-92328,2000,246848}, {-69125,28985,201918},
            {-40086,86923,149971}, {-1414,162875,101301}
        }};
        int calls=0;
        while(field<1100) {
            step();
            if(pilot(34).next_callback>first[34-28]+3600*calls) {
                const auto& wing=pilot(34);
                require(wing.separation_position==published.at(calls),"published approach position");
                if(!calls) {
                    require(pilot(33).position!=pilot(33).separation_position,"leader already moving");
                    require(wing.motion.velocity==steering::Vector{1650,1919,-3195},"neighbour force");
                }
                ++calls;
            }
            for(int id:{32,33,34}) {
                const int initial=first[id-28];
                if(int(g.source_clock())>initial && int(g.source_clock())<initial+3599)
                    require(pilot(id).next_callback==initial+3600,"second callback spacing");
            }
        }
        require(fired(31)==1 && !fired(32) && !fired(33),"early proximity event");
        while(!fired(32) && field<1210)step();
        require(calls==4 && fired(32)==1 && !fired(33) &&
                g.source_clock()>=24500 && g.source_clock()<25000,"separate approach polls");
        while(!fired(33) && field<1210)step();
        require(fired(33)==1 && g.source_clock()>=25000 && g.source_clock()<25500,"following poll");
    }
    // Square skips the tracking shot. PAL then dispatches mode 2 first
    // and populates dust later in that same pass.
    session.restart();
    for(int field=0;field<225;++field)session.field(0);
    require(!session.panel.space_dust.count() && g.randomState()==202913827u,"tracking seed");
    session.field(2);
    require(g.entry==Scenario::Entry::none && session.panel.space_dust.count()==50 &&
            g.randomState()==2781016309u,"skipped dust order");
    spacing();
    std::cout<<"PASS Final Assault loader depth, handover, offscreen spacing and restart\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
