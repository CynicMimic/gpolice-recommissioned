// Controlled Hor+ side-area aircraft destruction for screenshots and checks.
//
// woj-wide-breakup-check ASSETS OUTPUT EXTENT DEGREES [DISTANCE [WIDTH HEIGHT]]
//
// Starts the mission as a player would (three Cross acknowledgements), places
// the first active non-player aircraft at DEGREES to the right of the camera
// and 3 degrees below it, DISTANCE units away (default 5,000), destroys it,
// and captures widescreen frames (default 1920x1080) after its final
// destruction. EXTENT is the session's presentation factor: 1 reproduces
// source100 (no side-area effects); pass the drawable's Hor+ factor (1.3333 at
// 16:9, 1.7778 at 21:9) for this build. The renderer is widescreen in both
// cases, so only side-area effect creation differs. The log records both
// classifiers' verdicts at placement. Use a private display and dummy audio.
#include "session.hpp"
#include "effect_visibility.hpp"
#include <SDL.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;
int main(int argc,char** argv) try {
    if(argc!=5 && argc!=6 && argc!=8){std::cerr<<"usage: woj-wide-breakup-check ASSETS OUTPUT EXTENT DEGREES [DISTANCE [WIDTH HEIGHT]]\n";return 64;}
    const int width=argc==8?std::stoi(argv[6]):1920,height=argc==8?std::stoi(argv[7]):1080;
    const std::filesystem::path assets=argv[1],output=argv[2];
    const double extent=std::stod(argv[3]),degrees=std::stod(argv[4]);
    std::filesystem::create_directories(output);
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window* window=SDL_CreateWindow("wide breakup",0,0,width,height,SDL_WINDOW_OPENGL);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    const auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session s(world,assets,audio,false);
    Renderer renderer(window,world,assets/"hud.bin");
    renderer.set_presentation({true,true});
    // Acknowledge any tutorial panel with Cross, pressed then released, as a
    // player would; otherwise the mission waits on it.
    bool pressed=false;
    auto field=[&] {
        const unsigned pad=s.panel.screen==Screen::training && !pressed ? 1u : 0u;
        pressed=pad!=0;
        s.set_presentation_extent(extent);s.field(pad);
    };
    for(int i=0;i<34;++i)field();
    int id=-1;
    for(const auto& a:s.scenario.actors)
        if(a.active && !a.destroyed && a.id!=s.scenario.player_id && (a.actor_class==1 || a.actor_class==3) && a.steering.active){id=a.id;break;}
    if(id<0)throw std::runtime_error("No active aircraft to place");
    // Camera rotation from Renderer::camera (world to view); its transpose maps back.
    const auto view=scene_view(s.flight,s.panel.external,s.scenario.scriptedView(),s.panel.camera_shake.yaw,s.panel.camera_shake.pitch);
    const double cy=std::cos(view.yaw),sy=std::sin(view.yaw),cp=std::cos(view.pitch),sp=std::sin(view.pitch),cr=std::cos(view.roll),sr=std::sin(view.roll);
    const double m[3][3]={{cy*cr+sy*sp*sr,-cp*sr,-sy*cr+cy*sp*sr},{cy*sr-sy*sp*cr,cp*cr,-sy*sr-cy*sp*cr},{-sy*cp,-sp,-cy*cp}};
    const double h=degrees*M_PI/180,v=-3*M_PI/180,distance=argc>=6?std::stod(argv[5]):5000;
    const double local[3]={std::tan(h)*distance,std::tan(v)*distance,-distance};
    auto& actor=s.scenario.actors[id];
    for(int k=0;k<3;++k) {
        const double delta=m[0][k]*local[0]+m[1][k]*local[1]+m[2][k]*local[2];
        const double at=(k==0?view.eye.x:k==1?view.eye.y:view.eye.z)+delta;
        actor.steering.position[k]=int(std::lround(at));actor.steering.fraction[k]=0;actor.steering.motion.velocity[k]=0;
    }
    actor.position={double(actor.steering.position[0]),double(actor.steering.position[1]),double(actor.steering.position[2])};
    std::ofstream log(output/"frames.txt");
    {   // The game's own classifiers at placement: original PAL view and the widened view for this drawable.
        const auto tables=load_steering_tables(assets/"steering.bin");
        const double angle=65536./6.283185307179586;
        const auto basis=steering::body_matrix(tables,std::lround(-view.roll*angle),std::lround(-view.pitch*angle),std::lround(view.yaw*angle));
        const auto original=effect_view(flight_math::fixed(view.eye),basis,false),wide=effect_view(flight_math::fixed(view.eye),basis,false,width/(height*4.0/3));
        const auto radius=world.model_radii.count(actor.model)?world.model_radii.at(actor.model)*actor.drawable_scale/256:0;
        log<<"placed actor "<<id<<" model "<<actor.model<<" radius "<<radius<<" at "<<degrees<<" degrees, "<<distance<<" units: original "
           <<original.visible(actor.steering.position,radius)<<" widened "<<wide.visible(actor.steering.position,radius)<<'\n';
    }
    s.scenario.damage(id,1000000);
    int death=-1;
    for(int n=0;n<400;++n) {
        field();
        const auto& a=s.scenario.actors[id];
        if(death<0 && a.destroyed && (!a.active || !a.death_until)) {
            death=n;
            double d[3]={a.position.x-view.eye.x,a.position.y-view.eye.y,a.position.z-view.eye.z},cam[3]{};
            for(int r=0;r<3;++r)cam[r]=m[r][0]*d[0]+m[r][1]*d[1]+m[r][2]*d[2];
            log<<"death field "<<s.fields<<" actor "<<id<<" model "<<a.model<<" horizontal "<<std::atan2(cam[0],-cam[2])*180/M_PI
               <<" vertical "<<std::atan2(cam[1],-cam[2])*180/M_PI<<'\n';
        }
        if(death>=0) {
            const int after=n-death;
            if(after==4 || after==10 || after==18 || after==28 || after==40 || after==60) {
                renderer.frame(s.scenario,s.flight,s.panel);
                const auto name="after-"+std::to_string(after);
                renderer.capture(output/(name+".ppm"));
                log<<name<<" field "<<s.fields<<" side-area effects "<<s.panel.wide_effects.size()<<" fragments "<<s.panel.wide_fragments.size()
                   <<" lights "<<s.panel.wide_lights.size()<<" original effects "<<s.panel.effects.size()<<" fragments "<<s.panel.fragments.size()<<'\n';
            }
            if(after>60)break;
        }
    }
    log<<"state ";s.report(log);
    if(death<0)throw std::runtime_error("The placed aircraft did not reach its final destruction");
    SDL_Quit();
    return 0;
} catch(const std::exception& e) {std::cerr<<"woj-wide-breakup-check: "<<e.what()<<'\n';return 1;}
