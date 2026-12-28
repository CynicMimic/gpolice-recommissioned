// Read PAL finish clocks from a trace file and emit the two native poses.
// See docs/native-cutscenes.md. No scene state is injected from the reference.
#include "session.hpp"
#include "frame_interpolation.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>
namespace woj::mission {
struct ScenarioProbe {
    static void print(const Scenario& g) {
        auto c=g.scriptedView();
        if(!c){std::cout<<" -1 -1 0 0 0 0 0 0";return;}
        std::cout<<" "<<g.viewpoint<<" "<<g.view_target<<" "<<c->eye.x<<" "<<c->eye.y<<" "<<c->eye.z;
        for(int i=6;i<9;++i)std::cout<<" "<<c->basis[i];
    }
};
}
using namespace woj::mission;
int main(int argc,char**argv)try {
    if(argc<3 || argc>4 || (argc==4 && std::string_view(argv[3])!="--credits"))
        throw std::runtime_error("Usage: woj-camera-callbacks ASSETS TRACE [--credits]");
    if(SDL_Init(SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    std::ifstream in(argv[2]); if(!in)throw std::runtime_error("Cannot read callback trace");
    const std::filesystem::path assets(argv[1]);
    const bool credits=argc==4;
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session s(world,assets,audio,false,{},100000,woj::display::TrafficDensity::high,1,credits);
    auto& g=s.scenario;
    int prev=0,now=0;
    FrameInterpolation blend;
    std::cout<<std::setprecision(12);
    int count=0;
    for(std::string line;std::getline(in,line);) {
        if(line.compare(0,7,"finish ")!=0)continue;
        const int at=std::stoi(line.substr(7));
        if(at<100 || (credits && (at<20546 || at>=96546)))continue;
        while(now<at && s.panel.screen!=Screen::result && s.fields<5500) {
            prev=now;blend.before_field(s);s.field(0);now=g.source_clock();
        }
        if(now<at)break;
        if(now<=prev || at<prev)throw std::runtime_error("bad clock");
        ++count;
        std::cout<<at<<" "<<prev<<" "<<now<<" "<<int(s.panel.screen);
        ScenarioProbe::print(g);
        {
            auto control=blend.apply(s,double(at-prev)/(now-prev));
            std::cout<<" "<<blend.stats().blended;
            ScenarioProbe::print(g);
        }
        std::cout<<"\n";
    }
    if(!count)throw std::runtime_error("No eligible callbacks");
} catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
