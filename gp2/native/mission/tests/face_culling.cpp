// woj-face-culling-check: which blended faces of a shape are drawn
// (docs/native-weapon-effects.md#camera-facing-faces).
//
//   woj-face-culling-check [ASSETS]
//
// Without ASSETS: the rule against the headers and planes read from the PAL
// disc. With an imported Story 1 (a folder with world.bin): the renderer draws
// each shape alone and its light is measured, from the front and from behind.
#include "../session.hpp"
#include "../city_face_pairs.hpp"
#include <cmath>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

using namespace woj::mission;
namespace {
int failures=0,checks=0;
void expect(bool ok,const std::string& what) {++checks;if(!ok){++failures;std::cerr<<"FAIL: "<<what<<'\n';}}

// SHP header word 0 and the z sign of each authored plane (-1 faces the camera).
struct Shape {const char* name;std::uint16_t header;std::vector<int> planes;unsigned shown;};
const Shape shapes[]={
    {"4976, haze",0x6aa1,{1},1},
    {"4978, orange haze",0x6aa1,{1},1},
    {"5092, rays",0x7aa1,{1,1,1,1,1,1,1,1,1,1,1},11},
    {"3041, a face each way",0x6aa1,{-1,1},2},
    {"4981, camera-facing neighbour",0x6aa1,{-1},1},
    {"4213, dropship: near and far wall of a taper",0x9381,{-1,1},1},
    {"4972, ring seen from its front",0x6a81,{-1},1},
    {"4972, ring seen from behind",0x6a81,{1},0},
    {"4978 from a cache without model-shapes.bin",0,{1},0},
};

void rule() {
    for(const auto& shape:shapes) {
        unsigned shown=0;
        for(int z:shape.planes)shown+=!blended_front_only(shape.header) || z<0;
        expect(shown==shape.shown,std::string(shape.name)+": "+std::to_string(shown)+" faces shown, expected "+std::to_string(shape.shown));
    }
}

void city_pairs() {
    WorldMesh mesh;
    const WorldVertex a{0,0,0},b{1,0,0},c{1,1,0},d{0,1,0};
    // Opposite triangulation of ABCD, an unrelated triangle between them.
    mesh.vertices={a,b,c,a,c,d, a,b,d, d,c,b,d,b,a};
    mesh.face_flags.resize(5);
    mesh.light_groups={{{},0,15}};
    mesh.vertices[9].r=1;
    auto pairs=city_face_pairs(mesh);
    // The intervening triangle ABD is itself the reverse of DBA.
    expect(pairs.size()==1 && pairs[0].first==0 && pairs[0].end==15,"adjacent paired runs merge");
    mesh.vertices[6].z=1;
    pairs=city_face_pairs(mesh);
    expect(pairs.size()==2 && pairs[0].first==0 && pairs[0].end==6 &&
           pairs[1].first==9 && pairs[1].end==15,"different diagonal and colours, separated runs");
    mesh.face_flags.back()=0x100;
    expect(city_face_pairs(mesh).empty(),"a translucent reverse does not hide the original");
    mesh.face_flags.back()=0;
    mesh.light_groups={{{},0,6},{{},6,9}};
    expect(city_face_pairs(mesh).empty(),"different placements or materials never pair");
    mesh.vertices={a,b,c,a,b,c};
    mesh.face_flags.resize(2);
    mesh.light_groups={{{},0,6}};
    expect(city_face_pairs(mesh).empty(),"same winding stays two-sided");
    mesh.vertices={a,b,c,b,a,c};
    pairs=city_face_pairs(mesh);
    expect(pairs.size()==1 && pairs[0].end==6,"cyclic reverse triangle");
    mesh.light_groups.clear();
    mesh.batches={{1,0,3},{2,3,3}};
    expect(city_face_pairs(mesh).size()==1,"moving sheet with separately painted sides");
    mesh.shape_flags=0x20;
    expect(city_face_pairs(mesh).empty(),"camera-facing effects keep both windings");
    mesh.shape_flags=0;
    mesh.vertices.back().z=.001f;
    expect(city_face_pairs(mesh).empty(),"nearby layers are distinct");
    mesh.vertices.back()=c;
    mesh.face_flags.clear();
    expect(city_face_pairs(mesh).empty(),"no face metadata retains the previous draw");
}

void partial_walls() {
    // A small reversed corner crosses the diagonal of a larger panel.
    // Neither half of that panel may be removed from the depth pass.
    const WorldVertex a{0,0,0},b{4,0,0},c{4,4,0},d{0,4,0},e{0,2,0},f{3,0,0};
    WorldMesh mesh;
    mesh.vertices={a,b,c,a,c,d, a,e,f};
    mesh.face_flags.resize(3);
    mesh.light_groups={{{},0,9}};
    std::vector<CityVertexRange> partial;
    auto overlaps=[&] {
        const auto full=city_face_pairs(mesh,&partial);
        expect(full.empty(),"partial covers are not full pairs");
        return !partial.empty();
    };
    expect(overlaps() && partial.size()==1 && partial[0].first==0 && partial[0].end==9,
           "opposite corner overlaps both triangles");
    for(auto& v:mesh.vertices)v.z=v.x+v.y;
    expect(overlaps(),"sloping panel");
    mesh.vertices.back().z+=.001f;
    expect(!overlaps(),"intersecting planes are not coplanar");
    mesh.vertices.back().z=f.x;
    mesh.face_flags.back()=0x100;
    expect(!overlaps(),"transparent corner is not repainted");
    mesh.face_flags.back()=0;
    mesh.light_groups={{{},0,6},{{},6,3}};
    expect(!overlaps(),"separate placement or material");
    mesh.light_groups.clear();
    expect(!overlaps(),"moving mesh retains the exact-pair rule");
    mesh.light_groups={{{},0,9}};
    std::swap(mesh.vertices[7],mesh.vertices[8]);
    expect(!overlaps(),"same winding");
    mesh.vertices={a,b,c,a,c,d, a,f,{0,-2,0}};
    expect(!overlaps(),"only a shared edge");
    mesh.vertices.back()=b;
    expect(!overlaps(),"zero area");
    mesh.vertices={a,b,c,a,c,d, {5,5,0},{5,3,0},{3,5,0}};
    expect(!overlaps(),"only a shared point despite overlapping bounds");
    mesh.vertices={a,b,c,a,c,d, {-1,2,0},{2,5,0},{5,2,0}};
    expect(overlaps(),"crossing edges without a shared vertex");
}

void drawn(const std::filesystem::path& assets) {
    SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
    auto* window=SDL_CreateWindow("Private face check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    auto world=load_world(assets/"world.bin");
    // Made from 4981's own quad, dimmed so that two of them do not saturate:
    // the quad, the quad with its back to it (as 3041), the same two walls on a
    // shape that is not camera-facing, and 4978 without its header.
    WorldMesh one=world.models.at(4981);
    for(auto& v:one.vertices){v.r*=.4f;v.g*=.4f;v.b*=.4f;}
    WorldMesh two=one;
    if(two.batches.size()!=1)throw std::runtime_error("Unexpected SHP 4981");
    for(std::size_t i=0;i+2<one.vertices.size();i+=3) {
        two.vertices.push_back(one.vertices[i]);two.vertices.push_back(one.vertices[i+2]);two.vertices.push_back(one.vertices[i+1]);
        two.face_flags.push_back(one.face_flags[i/3]);
    }
    two.batches[0].count*=2;
    WorldMesh walls=two;walls.shape_flags&=~0x20;
    WorldMesh bare=world.models.at(4978);bare.shape_flags=0;
    enum {single=60001,both,taper,headerless};
    world.models[single]=one;world.models[both]=two;world.models[taper]=walls;world.models[headerless]=bare;
    for(auto& region:world.regions){region.geometry={};region.force_field={};region.replacements.clear();}
    MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
    Renderer renderer(window,world,assets/"hud.bin");
    renderer.set_effects(woj::display::Effects::original,0);
    for(int n=0;n<700;++n){PlayerInput in;in.confirm=s.panel.screen!=Screen::flight && n%10==0;s.field(in);}
    if(s.panel.screen!=Screen::flight)throw std::runtime_error("The mission did not reach flight");
    s.panel.radio.clear();s.panel.effects.clear();s.panel.wide_effects.clear();
    for(auto& actor:s.scenario.actors)actor.model=0;
    s.scenario.civilians.slots.clear();
    auto picture=[&] {
        renderer.frame(s.scenario,s.flight,s.panel);
        std::vector<unsigned char> p(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;
    };
    const double yaw=s.flight.yaw;const Vec3 ahead{std::sin(yaw),0,std::cos(yaw)};
    const auto empty=picture();
    GLint front=0,mode=0;glGetIntegerv(GL_FRONT_FACE,&front);glGetIntegerv(GL_CULL_FACE_MODE,&mode);
    const bool cull=glIsEnabled(GL_CULL_FACE);
    // facing: 0 no normal (camera-facing or unturned), 1 its +z towards the eye, -1 away.
    auto light=[&](int model,int facing) {
        MeshEffect e;e.model=model;e.duration=1000;e.start_scale=e.end_scale=256;e.start=pal_clock(s.panel.elapsed_fields);
        e.origin={s.flight.position.x+ahead.x*14000,s.flight.position.y+1500,s.flight.position.z+ahead.z*14000};
        e.normal={-ahead.x*facing,0,-ahead.z*facing};
        s.panel.effects={e};const auto p=picture();s.panel.effects.clear();
        long sum=0;for(std::size_t i=0;i<p.size();++i)sum+=int(p[i])-int(empty[i]);
        GLint f=0,m=0;glGetIntegerv(GL_FRONT_FACE,&f);glGetIntegerv(GL_CULL_FACE_MODE,&m);
        expect(f==front && m==mode && bool(glIsEnabled(GL_CULL_FACE))==cull,"SHP "+std::to_string(model)+" leaves the culling state as it was");
        std::cout<<"SHP "<<model<<" facing "<<facing<<" light "<<sum<<'\n';
        return sum;
    };
    for(int model:{4976,4978,5092,4981})expect(light(model,0)>10000,"SHP "+std::to_string(model)+" is drawn");
    if(world.models.count(3041))expect(light(3041,0)>10000,"SHP 3041 is drawn");
    const long quad=light(single,0),pair=light(both,0);
    expect(quad>10000 && std::labs(pair-2*quad)<quad/50,"a camera-facing shape adds both of its faces");
    const long towards=light(taper,1),away=light(taper,-1);
    expect(towards>10000 && std::labs(towards-away)<towards/50 && std::labs(towards-quad)<quad/5,"a model adds one wall of two");
    const long ring_a=light(4972,1),ring_b=light(4972,-1);
    expect((ring_a==0)!=(ring_b==0),"ring 4972 is one-sided");
    expect(light(headerless,0)==0,"4978 without a header stays hidden, as before");
    SDL_Quit();
}
}
int main(int argc,char** argv) try {
    rule();
    city_pairs();
    partial_walls();
    if(argc>1)drawn(argv[1]);
    std::cout<<checks-failures<<" of "<<checks<<" checks passed\n";
    return failures!=0;
} catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
