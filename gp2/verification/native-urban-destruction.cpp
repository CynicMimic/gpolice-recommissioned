// Controlled PAL city scenarios through the normal simulation field.
#include "session.hpp"
#include "flight_geometry.hpp"
#include <iostream>

namespace woj::mission {
struct ScenarioProbe {
    static void fire(Scenario& s,int event) {s.fire(event);}
    static void command(Scenario& s,unsigned code,int actor) {s.action({code,{actor}});}
};
}
using namespace woj::mission;

static void require(bool ok,const char* message) {
    if(!ok)throw std::runtime_error(message);
}
static void wall(Session& game,int id,bool collision,bool expect_contact) {
    auto& actor=game.scenario.actors.at(id);
    auto& c=actor.steering;
    const auto prior=actor;
    auto& world=*game.panel.collision;
    const int region=game.panel.world_region;
    auto half=flight_math::fixed(actor.collision_half);
    for(auto& v:half)v=std::min(v,4000)*256;
    for(const auto& b:world.regions.at(region)) {
        if(b.shape<=0 || b.half[0]<2000 || b.half[1]<3000 || b.half[2]<2000)continue;
        if(b.half[0]>35000 || b.half[2]>35000 ||
           std::abs(b.center[0]-game.flight.position.x)>350000 ||
           std::abs(b.center[2]-game.flight.position.z)>350000)continue;
        auto at=b.center;
        at[0]-=b.half[0]+half[0]/256+700;
        const auto hit=world.sweep(region,{at[0]*256,at[1]*256,at[2]*256},{16384,0,0},20,half,true);
        if(hit.normal[0]!=-16384 || hit.tick<=0 || hit.tick>=18)continue;
        actor.position=flight_math::world_vec(at);
        actor.active=c.active=true;actor.order=0;c.position=at;c.fraction={};
        c.motion.velocity={16384,0,0};c.next_callback=c.last_clock+1000;
        ScenarioProbe::command(game.scenario,collision?63:62,id);
        game.field(0);
        require(c.motion.velocity[0]==(expect_contact?-8192:16384),"unexpected wall response");
        require((c.position[0]<at[0]+hit.tick*64)==expect_contact,"aircraft crossed the wall");
        std::cout<<"aircraft "<<id<<" type "<<c.type<<" collision "<<collision<<" wall "<<b.shape
                 <<" from "<<at[0]<<","<<at[1]<<","<<at[2]<<" tick "<<hit.tick<<" resulting velocity "<<c.motion.velocity[0]<<"\n";
        actor=prior;
        return;
    }
    throw std::runtime_error("No test facade");
}
static void placed(Session& game,int id,bool scripted,Renderer* renderer,const std::filesystem::path& out) {
    auto& a=game.scenario.actors.at(id);
    game.scenario.returnPlayerView();
    if(scripted) {
        // Same street and heading as the PAL controlled ambush capture.
        game.flight.position={6770000,20000,1999000};game.flight.yaw=-1.59;game.flight.pitch=0;
    }
    ScenarioProbe::command(game.scenario,5,id);
    auto capture=[&](int field) {
        if(!renderer || !scripted)return;
        renderer->frame(game.scenario,game.flight,game.panel);
        renderer->capture(out/(std::to_string(id)+"-"+std::to_string(field)+".ppm"));
    };
    capture(0);
    if(scripted)ScenarioProbe::command(game.scenario,7,id);
    else game.scenario.damage(id,a.max_hull+1);
    game.field(0);
    const auto layers=std::count_if(game.panel.effects.begin(),game.panel.effects.end(),
        [](const auto& e){return e.duration>=1500 && e.budgeted && (e.model==4881 || e.model==4942 || e.model==4978);});
    require(layers==(scripted?20:10),"wrong initial blast layers");
    const auto& collision=*game.panel.collision;
    const CollisionData::PlacementKey key{int(a.spawn.x)>>7,int(a.spawn.z)>>7};
    auto removed=[&]{for(const auto& [r,placements]:collision.removed_placements)
                          if(placements.count(key))return true;
                      return false;};
    int fields=1;
    while(fields<45 && !removed()) {game.field(0);++fields;if(fields==15)capture(fields);}
    capture(fields);
    require(fields==38 || fields==39,"wrong replacement deadline");
    if(scripted)require(game.panel.destruction_flash.start>=0,"missing removal flash");
    require(std::any_of(game.panel.effects.begin(),game.panel.effects.end(),[](const auto& e){return e.model==4978;}),"blast ended before scenery swap");
    const int groups=std::count_if(game.panel.fragments.begin(),game.panel.fragments.end(),
        [&](const auto& f){return f.model==a.model && f.scenery_fall_at>=0;});
    if(scripted)require(groups==0,"zero-radius group launched");
    else {
        require(groups==3 && !game.scenario.placed_replacements.empty(),"missing debris or damaged model");
        require(game.panel.destruction_flash.start<0,"offscreen scenery flashed the cockpit");
    }
    std::cout<<"placed "<<id<<" model "<<a.model<<" to "<<a.hierarchy<<" layers "<<layers
             <<" removal field "<<fields<<" flash "<<(game.panel.destruction_flash.start>=0?game.panel.destruction_flash.duration:0)<<" groups "<<groups<<"\n";
    for(int f=fields+1;f<=140;++f) {game.field(0);if(f==65 || f==105 || f==140)capture(f);}
}
static void enter(Session& game) {
    game.field(0);
    for(int n=0;n<60 && game.panel.screen==Screen::training && !game.panel.tutorial_ready();++n)
        game.field(0);
    game.field(1);game.field(0);
    require(game.panel.screen==Screen::flight,"city scenario did not enter flight");
}
static void ambush(Session& game,Renderer* renderer,const std::filesystem::path& out) {
    game.restart();enter(game);
    game.scenario.returnPlayerView();game.flight.position={6770000,20000,1999000};
    game.flight.yaw=-1.59;game.flight.pitch=0;
    ScenarioProbe::fire(game.scenario,27);
    for(int field=1;field<=140;++field) {
        game.field(0);
        if(field==39) {
            require(game.panel.collision->removed_placements.at(game.panel.world_region).size()==4,
                    "ambush left a wall registered");
            require(game.panel.destruction_flash.duration==1100 && game.panel.destruction_flash.start>=0,
                    "ambush flash missing");
        }
        if(renderer && (field==1 || field==15 || field==39 || field==65 || field==105 || field==140)) {
            renderer->frame(game.scenario,game.flight,game.panel);
            renderer->capture(out/("ambush-"+std::to_string(field)+".ppm"));
        }
    }
    std::cout<<"ambush event 27 removed four sections at field 39\n";
}
int main(int argc,char** argv) try {
    if(argc!=3 && argc!=4)throw std::runtime_error("Expected Story 1 and 2 asset directories");
    if(SDL_Init(SDL_INIT_AUDIO|(argc==4?SDL_INIT_VIDEO:0))!=0)throw std::runtime_error(SDL_GetError());
    SDL_Window* window=nullptr;
    if(argc==4) {
        window=SDL_CreateWindow("Scenery verification",0,0,640,504,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
        if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    }
    for(int story=1;story<=2;++story) {
        const std::filesystem::path dir=argv[story];
        auto world=load_world(dir/"world.bin");MissionAudio audio(dir/"audio");
        Session game(world,dir,audio,false);
        enter(game);
        if(story==1) {
            wall(game,5,true,true);wall(game,6,false,false);wall(game,6,true,true);
            wall(game,8,true,false);
        }
        std::unique_ptr<Renderer> renderer;
        if(window)renderer=std::make_unique<Renderer>(window,world,dir/"hud.bin");
        const std::filesystem::path out=argc==4?argv[3]:"";
        placed(game,story==1?108:95,story==1,renderer.get(),out);
        if(story==1)ambush(game,renderer.get(),out);
    }
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<"\n";return 1;}
