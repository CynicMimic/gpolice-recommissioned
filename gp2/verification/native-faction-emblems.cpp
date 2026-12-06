// Compare the game's two urban readouts against the private PAL materials.
#include "session.hpp"
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>

using namespace woj::mission;
namespace {
using Pixels=std::vector<unsigned char>;
void require(bool ok,const char* reason) {if(!ok)throw std::runtime_error(reason);}
Pixels crop(const ViewRect& frame,int x,int width,int height,const std::filesystem::path& file) {
    const int x0=frame.x+x*frame.w/320,x1=frame.x+(x+width)*frame.w/320;
    const int y1=frame.y+frame.h-32*frame.h/252,y0=frame.y+frame.h-(32+height)*frame.h/252;
    const int w=x1-x0,h=y1-y0;
    Pixels data(size_t(w)*h*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(x0,y0,w,h,GL_RGB,GL_UNSIGNED_BYTE,data.data());
    if(!file.empty()) {
        std::ofstream out(file,std::ios::binary);
        out<<"P6\n"<<w<<' '<<h<<"\n255\n";
        for(int row=h-1;row>=0;--row)out.write(reinterpret_cast<const char*>(&data[row*w*3]),w*3);
        require(bool(out),"failed to save emblem crop");
    }
    return data;
}
// Materials 3063 and 3066 occupy 31 HUD units and contain 32 texels per axis.
// Average physical pixel centres inside a run of original texels. glReadPixels
// stores the last screen row first, while the PAL material is top-down.
double strip_green(const Pixels& pixels,const ViewRect& frame,int anchor,int first,int end,int row) {
    auto edge=[](int anchor,int texel,int extent,int units) {
        const double position=(anchor+texel*31./32)*extent/units;
        return int(std::ceil(position-.5))-anchor*extent/units;
    };
    const int x0=edge(anchor,first,frame.w,320),x1=edge(anchor,end,frame.w,320);
    const int y0=edge(32,row,frame.h,252),y1=edge(32,row+1,frame.h,252);
    const int w=(anchor+31)*frame.w/320-anchor*frame.w/320;
    const int h=63*frame.h/252-32*frame.h/252;
    int green=0;
    for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x)
        green+=pixels[3*((h-1-y)*w+x)+1];
    return double(green)/((x1-x0)*(y1-y0));
}

void check_source_tones(int side,const ViewRect& frame,int anchor,const Pixels& pal,const Pixels& hd,
                        const Pixels& background) {
    if(side==2 || side==4 || side==5) {
        const double left=strip_green(hd,frame,anchor,7,12,7);
        const double right=strip_green(hd,frame,anchor,19,24,7);
        const double original_right=strip_green(pal,frame,anchor,19,24,7);
        require(std::abs(left-right)<4 && std::abs(right-original_right)<15,
                "shield rails do not both use the right-hand ink");
        const int w=(anchor+31)*frame.w/320-anchor*frame.w/320;
        const double axis=((anchor*frame.w)%320+15.5*31*frame.w/32)/320.;
        const int last=std::lround(2*axis)-1;
        for(size_t row=0;row<hd.size();row+=3*w)for(int x=0;x<last-x;++x) {
            const auto first=row+3*x,peer=row+3*(last-x);
            // The separate blue waypoint indicator can show through the key.
            if(std::equal(background.begin()+first,background.begin()+first+3,background.begin()+peer))
                require(std::equal(hd.begin()+first,hd.begin()+first+3,hd.begin()+peer),
                        "shield left half does not reflect the right at this pixel phase");
        }
    } else if(side==3) {
        // These one-texel strokes are plateaus of green 52. The first HD
        // treatment replaced the dark green with near-black cutouts.
        auto compare=[&](int first,int end,int row) {
            return std::abs(strip_green(hd,frame,anchor,first,end,row)-strip_green(pal,frame,anchor,first,end,row));
        };
        const double tolerance=frame.h>=2160?17.:23.;
        require(compare(4,9,10)<=tolerance && compare(11,16,10)<=tolerance,"civilian brow ink differs from PAL");
        require(compare(7,13,18)<=tolerance,"civilian mouth ink differs from PAL");
        const double cheek=strip_green(hd,frame,anchor,4,8,13);
        require(compare(4,8,13)<1,"civilian cheek centre lost its flat ink");
        for(int corner:{6,13}) {
            const double recess=cheek-strip_green(hd,frame,anchor,corner,corner+1,19);
            require(recess>1 && recess<10,"civilian mouth corner shading is missing or too heavy");
        }
        const double lid_tolerance=frame.h>=2160?14.:22.;
        require(compare(4,8,11)<lid_tolerance && compare(12,16,11)<lid_tolerance,"civilian lid shading differs from PAL");
        require(compare(2,3,14)<17 && compare(17,18,14)<17,"civilian cheek turn differs from PAL");
    }
}
double overlap(const Pixels& a,const Pixels& b,const Pixels& background) {
    size_t both=0,either=0;
    for(size_t i=1;i<a.size();i+=3) {
        const bool p=int(a[i])-background[i]>75,q=int(b[i])-background[i]>75;
        both+=p && q;either+=p || q;
    }
    require(either>80,"no emblem ink at expected anchor");
    require(a!=b,"HD crop is identical to nearest PAL sprite");
    return double(both)/either;
}
void check_phosphor(const Pixels& background,const Pixels& clean,const Pixels& normal,const Pixels& maximum) {
    size_t lit_core=0,lit_halo=0,stronger=0;
    for(size_t green=1;green<clean.size();green+=3) {
        if(clean[green]>background[green]+100 && normal[green]>clean[green]+8) {
            ++lit_core;
            if(maximum[green]>normal[green]+4)++stronger;
        }
        // At 75 the core alone gains 40%. A dark slot or transparent pixel
        // brighter than that bound must have received light from nearby ink.
        if(clean[green]<32 && normal[green]>1.40*clean[green]+4)++lit_halo;
    }
    require(lit_core>20 && lit_halo>8,"emblem needs both a luminous core and an exterior halo");
    require(stronger>20,"emblem did not respond to the maximum phosphor setting");
}
}
int main(int argc,char** argv) try {
    if(argc!=3)return 2;
    require(std::getenv("WOJ_CONFIG") && std::getenv("XDG_CONFIG_HOME"),"private configuration required");
    const std::filesystem::path assets=argv[1],out=argv[2];
    require(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO)==0,SDL_GetError());
    request_colour_depth();
    auto* window=SDL_CreateWindow("Private faction HUD",0,0,3840,2160,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    require(window && SDL_GL_CreateContext(window),SDL_GetError());
    GLint stencil=0;glGetIntegerv(GL_STENCIL_BITS,&stencil);
    require(stencil>0,"verification drawable needs the game's ink stencil for the compatibility halo");
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session s(world,assets,audio,false);
    Renderer renderer(window,world,assets/"hud.bin");
    s.scenario.cinematic=false;s.panel.screen=Screen::flight;
    s.panel.radio.clear();s.panel.cockpit_hidden=true;s.panel.tracked=8;
    auto& actor=s.scenario.actors.at(8);
    actor.active=true;actor.destroyed=false;actor.hull=0;actor.epp_resistance=0;
    s.scenario.actors.at(s.scenario.player_id).target=8;
    require(s.scenario.waypointActor()==8 && !s.scenario.waypointMarker(8),"expected actor waypoint");
    Presentation p;p.widescreen=true;
    auto draw=[&]{renderer.set_presentation(p);renderer.frame(s.scenario,s.flight,s.panel);};
    Pixels first;
    for(const auto& size:std::array<SDL_Point,3>{{{1280,960},{3840,2160},{1280,960}}}) {
        SDL_SetWindowSize(window,size.x,size.y);SDL_PumpEvents();
        int w,h;SDL_GL_GetDrawableSize(window,&w,&h);
        require(w==size.x && h==size.y,"drawable did not resize");
        const auto frame=widescreen_layout(w,h).frame;
        const auto dir=out/std::to_string(w);std::filesystem::create_directories(dir);
        for(int side=0;side<7;++side) {
            actor.side=side;
            const int width=side==0?63:31,height=side==0?15:31;
            const int left=side==0?8:side==2?12:13,right=side==0?275:side==2?280:281;
            auto crops=[&](const std::string& name){
                auto path=[&](const char* anchor)->std::filesystem::path {
                    if(name.empty())return {};
                    return dir/(name+"-"+anchor+"-"+std::to_string(side)+".ppm");
                };
                return std::array<Pixels,2>{crop(frame,left,width,height,path("target")),
                                            crop(frame,right,width,height,path("waypoint"))};
            };
            actor.requires_scan=true;actor.target_classified=false;
            p.hd_instruments=false;draw();const auto background=crops("");
            p.hd_instruments=true;p.phosphor_intensity=0;draw();const auto unknown=crops("");
            require(background==unknown,"unknown target has a visible emblem");
            p.phosphor_intensity=75;draw();require(crops("")==unknown,"unknown target emitted faction light");
            actor.requires_scan=false;p.hd_instruments=false;draw();const auto original=crops("pal");
            p.hd_instruments=true;p.phosphor_intensity=75;draw();const auto hd=crops("hd");
            if(w==1280 && side>=1 && side<=3) {
                constexpr const char* contexts[]={"","gang-context.ppm","marine-context.ppm","civilian-context.ppm"};
                renderer.capture(dir/contexts[side]);
            }
            p.phosphor_intensity=100;draw();const auto maximum=crops("max");
            p.phosphor_intensity=0;draw();const auto clean=crops("clean");
            for(size_t anchor=0;anchor<2;++anchor)
                check_phosphor(background[anchor],clean[anchor],hd[anchor],maximum[anchor]);
            check_source_tones(side,frame,left,original[0],clean[0],background[0]);
            check_source_tones(side,frame,right,original[1],clean[1],background[1]);
            const auto l=overlap(original[0],clean[0],background[0]),r=overlap(original[1],clean[1],background[1]);
            std::cout<<w<<'x'<<h<<" side "<<side<<" target "<<l<<" waypoint "<<r<<'\n';
            require(l>.82 && r>.82,"faction emblem no longer matches the original silhouette");
            if(side==0 && w==1280) {
                if(first.empty())first=hd[0];else require(first==hd[0],"resize round trip changed the emblem");
            }
        }
    }
    std::cout<<"PASS all factions, both HUD anchors, source tones, classification, phosphor and resize\n";
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
