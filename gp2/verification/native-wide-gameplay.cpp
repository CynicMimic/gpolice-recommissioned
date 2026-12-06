// Widescreen gameplay view ([Display] GameplayView) measurements and captures.
//
//   woj-wide-gameplay-check route ASSETS OUTPUT START PAD WIDTH HEIGHT GAMEPLAY CAPTURES
//   woj-wide-gameplay-check aircraft ASSETS OUTPUT WIDTH HEIGHT GAMEPLAY DEGREES DISTANCE FIELDS
//   woj-wide-gameplay-check fragment ASSETS OUTPUT WIDTH HEIGHT GAMEPLAY DEGREES DISTANCE
//
// GAMEPLAY is 4:3 (the original PAL view, source101 behaviour) or auto (the
// displayed Hor+ view). The renderer and the session's presentation extent are
// identical in both, exactly as the game sets them, so only the gameplay view
// differs. See docs/DISPLAY.md.
//
// route: replays a recorded pad (START flight or briefing; "run N MASK" lines)
// and measures, every field, in the urban 3D view:
//   - aircraft whose centre is in the displayed side area (outside the 4:3
//     edge, tan 0.64, inside the Hor+ edge), their AI drawable flag and their
//     AI callbacks;
//   - target projections inside the original acquisition box but beyond the
//     4:3 edge, and how far the reticle moves from the centre;
//   - every civilian spawn within the original 100,000-unit cone range, and
//     whether its padded body is inside the displayed or the 4:3 view.
//   The first CAPTURES civilian spawns in the side area are rendered.
// aircraft: places the first active AI aircraft DEGREES right of the camera,
//   3 degrees below, DISTANCE away, at rest, and logs its AI callbacks.
// fragment: on an orbital mission, turns the first asteroid into a fracture
//   fragment at DEGREES and DISTANCE and brings its wake deadline forward. The
//   original removes a fragment that is off its view at the deadline.
// Use a private display, HOME and dummy audio; nothing reads GPoliceWOJ.ini.
#include "session.hpp"
#include "effect_visibility.hpp"
#include <SDL.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>

using namespace woj::mission;
namespace {
struct Camera {
    double m[3][3]{};
    Vec3 eye{};
    explicit Camera(const SceneView& v) : eye(v.eye) {
        const double cy=std::cos(v.yaw),sy=std::sin(v.yaw),cp=std::cos(v.pitch),sp=std::sin(v.pitch),cr=std::cos(v.roll),sr=std::sin(v.roll);
        const double r[3][3]={{cy*cr+sy*sp*sr,-cp*sr,-sy*cr+cy*sp*sr},{cy*sr-sy*sp*cr,cp*cr,-sy*sr-cy*sp*cr},{-sy*cp,-sp,-cy*cp}};
        for(int i=0;i<3;++i)for(int j=0;j<3;++j)m[i][j]=r[i][j];
    }
    // Camera space: x right, y up, depth forward (positive ahead).
    std::array<double,3> local(double x,double y,double z) const {
        const double d[3]={x-eye.x,y-eye.y,z-eye.z};
        std::array<double,3> c{};
        for(int r=0;r<3;++r)c[r]=m[r][0]*d[0]+m[r][1]*d[1]+m[r][2]*d[2];
        return {c[0],c[1],-c[2]};
    }
    Vec3 world(double degrees,double down,double distance) const {
        const double local[3]={std::tan(degrees*M_PI/180)*distance,std::tan(down*M_PI/180)*distance,-distance};
        Vec3 out=eye;
        for(int k=0;k<3;++k) {
            const double delta=m[0][k]*local[0]+m[1][k]*local[1]+m[2][k]*local[2];
            (k==0?out.x:k==1?out.y:out.z)+=delta;
        }
        return out;
    }
};
struct Harness {
    SDL_Window* window=nullptr;
    int width,height;
    WorldData world;
    MissionAudio audio;
    Session s;
    Renderer renderer;
    bool pressed=false;
    Harness(const std::filesystem::path& assets,int w,int h,bool briefing,bool follow)
        : width(w),height(h),world((init(w,h),load_world(assets/"world.bin"))),audio(assets/"audio"),
          s(world,assets,audio,briefing),renderer(window,world,assets/"hud.bin") {
        renderer.set_presentation({true,true});
        s.set_gameplay_follows_display(follow);
    }
    void init(int w,int h) {
        if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
        window=SDL_CreateWindow("wide gameplay",0,0,w,h,SDL_WINDOW_OPENGL);
        if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    }
    double extent() const {return renderer.layout_for(s.scenario.cinematic).extend;}
    // As main.cpp's sync_presentation, then one simulation field.
    void field(unsigned pad,bool restart=false) {
        const double e=extent();
        s.panel.space_dust.set_horizontal_extent(e);
        s.set_presentation_extent(e);
        s.field(pad,restart);
    }
    // Acknowledge tutorial panels with Cross, pressed then released.
    void idle() {
        const unsigned pad=s.panel.screen==Screen::training && !pressed ? 1u : 0u;
        pressed=pad!=0;field(pad);
    }
    Camera camera() const {
        return Camera(scene_view(s.flight,s.panel.external,s.scenario.scriptedView(),s.panel.camera_shake.yaw,s.panel.camera_shake.pitch));
    }
    void capture(const std::filesystem::path& file) {renderer.frame(s.scenario,s.flight,s.panel);renderer.capture(file);}
    // Approximate capture pixel of a camera-space point (Hor+ urban projection, distance 250).
    std::array<int,2> pixel(const std::array<double,3>& c,bool space) const {
        const double h=space?425:250,v=space?425.*2968/4096:250;
        const double frame=height*4.0/3, cx=width/2.0+(space?-9*frame/512:0);
        return {int(std::lround(cx+c[0]/c[2]*h*frame/(space?512:320))),int(std::lround(height/2.0-c[1]/c[2]*v*height/(space?256:252)))};
    }
};
bool gameplay_mode(const std::string& text) {
    if(text=="auto")return true;
    if(text=="4:3")return false;
    throw std::runtime_error("GAMEPLAY must be auto or 4:3");
}

int route(char** argv) {
    const std::filesystem::path assets=argv[2],output=argv[3];
    const std::string start=argv[4];
    const int width=std::stoi(argv[6]),height=std::stoi(argv[7]),captures=std::stoi(argv[9]);
    const bool follow=gameplay_mode(argv[8]);
    std::filesystem::create_directories(output);
    Harness h(assets,width,height,start=="briefing",follow);
    const double k=h.extent();
    std::ifstream pad(argv[5]);
    if(!pad)throw std::runtime_error("Cannot read pad");
    std::ofstream log(output/"route.txt");
    log<<"route extent "<<k<<" gameplay "<<argv[8]<<'\n';
    std::map<std::string,long> n;
    std::map<int,int> last_callback;
    std::vector<std::pair<bool,Vec3>> slots;
    int reticle_min=1<<20,reticle_max=-(1<<20),shot=0;
    auto measure=[&] {
        if(h.s.panel.screen!=Screen::flight || h.s.scenario.cinematic)return;
        const auto cam=h.camera();
        const auto& sc=h.s.scenario;
        ++n["fields"];
        // Aircraft and their AI drawable flag and callbacks.
        for(const auto& a:sc.actors) {
            if(!a.active || a.destroyed || a.id==sc.player_id || (a.actor_class!=1 && a.actor_class!=3) || !a.steering.active)continue;
            const auto c=cam.local(a.position.x,a.position.y,a.position.z);
            const bool range=std::max(std::abs(a.position.x-cam.eye.x),std::abs(a.position.z-cam.eye.z))<=111793;
            const double t=c[2]>0?std::abs(c[0])/c[2]:1e9,u=c[2]>0?std::abs(c[1])/c[2]:1e9;
            const bool side=range && c[2]>0 && t>0.64 && t<=0.64*k && u<=0.512;
            const bool inside=range && c[2]>0 && t<=0.64 && u<=0.512;
            const auto previous=last_callback.find(a.id);
            const bool called=previous!=last_callback.end() && previous->second!=a.steering.next_callback;
            last_callback[a.id]=a.steering.next_callback;
            if(inside){++n["aircraft_4x3_fields"];n["aircraft_4x3_callbacks"]+=called;}
            if(side) {
                ++n["aircraft_side_fields"];n["aircraft_side_ai_visible"]+=a.steering.visible;n["aircraft_side_callbacks"]+=called;
            }
        }
        // Target acquisition box and reticle.
        const auto& f=h.s.flight;
        reticle_min=std::min(reticle_min,f.reticle_x);reticle_max=std::max(reticle_max,f.reticle_x);
        n["reticle_off_centre_60"]+=std::abs(f.reticle_x-160)>60;
        bool side_box=false,side_current=false;
        for(const auto& t:f.target_projections()) {
            const bool box=std::abs(t.x-f.reticle_x)<100 && std::abs(t.y-f.reticle_y)<80;
            const bool beyond=t.x<0 || t.x>=320;
            if(t.visible && !t.excluded && box && beyond)side_box=true;
            if(t.id==f.acquisition.current && beyond)side_current=true;
        }
        n["target_side_box_fields"]+=side_box;n["target_side_current_fields"]+=side_current;
        n["scan_fields"]+=h.s.panel.target_scan.draw_actor>=0;
        // Civilian spawns.
        const auto& civ=sc.civilians;
        slots.resize(civ.slots.size());
        for(std::size_t i=0;i<civ.slots.size();++i) {
            const auto& slot=civ.slots[i];
            const Vec3 p{double(slot.road.position[0]),double(slot.road.position[1]),double(slot.road.position[2])};
            const auto& [was,old]=slots[i];
            const bool jumped=was && std::abs(p.x-old.x)+std::abs(p.z-old.z)>30000;
            if(slot.road.active && (!was || jumped)) {
                ++n["civilian_spawns"];
                const auto c=cam.local(p.x,p.y,p.z);
                const double dist=std::sqrt(c[0]*c[0]+c[1]*c[1]+c[2]*c[2]);
                const auto& half=civ.profiles[slot.row].half;
                const double pad=c[2]>0?*std::max_element(half.begin(),half.end())/c[2]:0;
                const double t=c[2]>0?std::abs(c[0])/c[2]-pad:1e9,u=c[2]>0?std::abs(c[1])/c[2]-pad:1e9;
                const bool near=dist<=100000;
                const bool shown=near && c[2]>0 && t<=0.64*k && u<=0.512, original=near && c[2]>0 && t<=0.64 && u<=0.512;
                n["civilian_spawns_near"]+=near;
                n["civilian_spawns_on_screen"]+=shown;
                n["civilian_spawns_side_only"]+=shown && !original;
                const auto px=h.pixel(c,false);
                log<<"spawn field "<<h.s.fields<<" slot "<<i<<" model "<<slot.model<<" distance "<<std::lround(dist)
                   <<" horizontal "<<(c[2]>0?std::atan2(c[0],c[2])*180/M_PI:999)<<" vertical "<<(c[2]>0?std::atan2(c[1],c[2])*180/M_PI:999)
                   <<" on_screen "<<shown<<" in_4x3 "<<original<<" pixel "<<px[0]<<' '<<px[1]<<'\n';
                if(shown && !original && shot<captures) {
                    const auto name="spawn-"+std::to_string(h.s.fields);
                    h.capture(output/(name+".ppm"));
                    log<<"capture "<<name<<" pixel "<<px[0]<<' '<<px[1]<<'\n';
                    ++shot;
                }
            }
            slots[i]={slot.road.active,p};
        }
    };
    std::string line;
    while(std::getline(pad,line)) {
        line=line.substr(0,line.find('#'));
        std::istringstream row(line);
        std::string op;int count=0;unsigned mask=0;
        if(!(row>>op) || op=="snap")continue;   // captures in recorded pads are not inputs
        if(op!="run" || !(row>>count>>std::hex>>mask))throw std::runtime_error("Unsupported pad line: "+line);
        for(int i=0;i<count;++i){h.field(mask&16383,mask&16384);measure();}
    }
    log<<"reticle_x "<<reticle_min<<' '<<reticle_max<<'\n';
    for(const auto& [key,value]:n)log<<"summary "<<key<<' '<<value<<'\n';
    log<<"state ";h.s.report(log);
    SDL_Quit();
    return 0;
}

int aircraft(char** argv) {
    const std::filesystem::path assets=argv[2],output=argv[3];
    const int width=std::stoi(argv[4]),height=std::stoi(argv[5]),fields=std::stoi(argv[9]);
    const bool follow=gameplay_mode(argv[6]);
    const double degrees=std::stod(argv[7]),distance=std::stod(argv[8]);
    std::filesystem::create_directories(output);
    Harness h(assets,width,height,false,follow);
    for(int i=0;i<34;++i)h.idle();
    int id=-1;
    for(const auto& a:h.s.scenario.actors)
        if(a.active && !a.destroyed && a.id!=h.s.scenario.player_id && (a.actor_class==1 || a.actor_class==3) && a.steering.active){id=a.id;break;}
    if(id<0)throw std::runtime_error("No active aircraft to place");
    const auto cam=h.camera();
    auto& actor=h.s.scenario.actors[id];
    const auto at=cam.world(degrees,-3,distance);
    const double xyz[3]={at.x,at.y,at.z};
    for(int k=0;k<3;++k){actor.steering.position[k]=int(std::lround(xyz[k]));actor.steering.fraction[k]=0;actor.steering.motion.velocity[k]=0;}
    actor.position={double(actor.steering.position[0]),double(actor.steering.position[1]),double(actor.steering.position[2])};
    std::ofstream log(output/"aircraft.txt");
    log<<"aircraft actor "<<id<<" model "<<actor.model<<" extent "<<h.extent()<<" gameplay "<<argv[6]<<" placed "<<degrees<<" degrees "<<distance<<'\n';
    int previous=actor.steering.next_callback,callbacks=0,side_callbacks=0,side_fields=0,side_visible=0;
    for(int n=1;n<=fields;++n) {
        h.idle();
        const auto& a=h.s.scenario.actors[id];
        const auto c=h.camera().local(a.position.x,a.position.y,a.position.z);
        const double angle=std::atan2(c[0],c[2])*180/M_PI;
        const bool side=c[2]>0 && std::abs(c[0])/c[2]>0.64 && std::abs(c[0])/c[2]<=0.64*h.extent();
        const bool called=a.steering.next_callback!=previous;previous=a.steering.next_callback;
        callbacks+=called;side_fields+=side;side_callbacks+=called && side;side_visible+=side && a.steering.visible;
        const auto px=h.pixel(c,false);
        log<<"field "<<n<<" callback "<<called<<" ai_visible "<<a.steering.visible<<" side "<<side<<" horizontal "<<angle
           <<" yaw "<<a.steering.motion.yaw<<" speed "<<std::lround(std::hypot(a.steering.motion.velocity[0],a.steering.motion.velocity[2]))
           <<" pixel "<<px[0]<<' '<<px[1]<<'\n';
        if(n==1 || n==40 || n==120)h.capture(output/("aircraft-"+std::to_string(n)+".ppm"));
        if(!a.active || a.destroyed)break;
    }
    log<<"summary callbacks "<<callbacks<<" side_fields "<<side_fields<<" side_callbacks "<<side_callbacks<<" side_ai_visible "<<side_visible<<'\n';
    log<<"state ";h.s.report(log);
    SDL_Quit();
    return 0;
}

int fragment(char** argv) {
    const std::filesystem::path assets=argv[2],output=argv[3];
    const int width=std::stoi(argv[4]),height=std::stoi(argv[5]);
    const bool follow=gameplay_mode(argv[6]);
    const double degrees=std::stod(argv[7]),distance=std::stod(argv[8]);
    std::filesystem::create_directories(output);
    Harness h(assets,width,height,false,follow);
    for(int i=0;i<60;++i)h.idle();
    auto& rocks=h.s.asteroid_actors_for_checks();
    auto it=std::find_if(rocks.begin(),rocks.end(),[](const auto& a){return !a.fragment;});
    if(it==rocks.end())throw std::runtime_error("No asteroid-field object to convert");
    const int id=it->id;
    const auto cam=h.camera();
    const auto at=cam.world(degrees,-2,distance);
    it->fragment=true;
    it->position={int(std::lround(at.x)),int(std::lround(at.y)),int(std::lround(at.z))};
    it->fraction={};it->velocity={};
    it->next=h.s.flight.collision_clock+300;
    const int deadline=it->next;
    std::ofstream log(output/"fragment.txt");
    log<<"fragment id "<<id<<" model "<<it->model<<" scale "<<it->scale<<" extent "<<h.extent()<<" gameplay "<<argv[6]
       <<" placed "<<degrees<<" degrees "<<distance<<" deadline "<<deadline<<'\n';
    int removed=-1;
    for(int n=1;n<=120;++n) {
        h.idle();
        auto& list=h.s.asteroid_actors_for_checks();
        const auto found=std::find_if(list.begin(),list.end(),[&](const auto& a){return a.id==id;});
        const bool present=found!=list.end();
        if(!present && removed<0)removed=n;
        std::array<double,3> c{};
        if(present)c=h.camera().local(found->position[0],found->position[1],found->position[2]);
        log<<"field "<<n<<" clock "<<h.s.flight.collision_clock<<" present "<<present;
        if(present) {
            const auto px=h.pixel(c,true);
            log<<" visible "<<found->visible<<" horizontal "<<std::atan2(c[0],c[2])*180/M_PI<<" next "<<found->next<<" pixel "<<px[0]<<' '<<px[1];
        }
        log<<'\n';
        if(n==2 || n==30 || n==90)h.capture(output/("fragment-"+std::to_string(n)+".ppm"));
    }
    log<<"summary removed_field "<<removed<<'\n';
    log<<"state ";h.s.report(log);
    SDL_Quit();
    return 0;
}
}

int main(int argc,char** argv) try {
    const std::string mode=argc>1?argv[1]:"";
    if(mode=="route" && argc==10)return route(argv);
    if(mode=="aircraft" && argc==10)return aircraft(argv);
    if(mode=="fragment" && argc==9)return fragment(argv);
    std::cerr<<"usage: woj-wide-gameplay-check route ASSETS OUTPUT START PAD WIDTH HEIGHT GAMEPLAY CAPTURES\n"
               "       woj-wide-gameplay-check aircraft ASSETS OUTPUT WIDTH HEIGHT GAMEPLAY DEGREES DISTANCE FIELDS\n"
               "       woj-wide-gameplay-check fragment ASSETS OUTPUT WIDTH HEIGHT GAMEPLAY DEGREES DISTANCE\n";
    return 64;
} catch(const std::exception& e) {std::cerr<<"woj-wide-gameplay-check: "<<e.what()<<'\n';return 1;}
