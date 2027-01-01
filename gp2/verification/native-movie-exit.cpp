// Count visible changes in the last movie fields and the standalone replay panel.
// Reads the unmodified Session, leaving the result and clocks untouched.
#include "session.hpp"
#include "frame_interpolation.hpp"
#include <algorithm>
#include <iostream>
#include <vector>

using namespace woj::mission;

struct Sample {
    int peak=0, nonzero=0, bright=0;
    unsigned long long sum=0;
};

int main(int argc,char** argv) try {
    if(argc!=3 || SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))return 2;
    auto* window=SDL_CreateWindow("Movie handoff",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    const std::filesystem::path assets=argv[1];
    const int expected=std::stoi(argv[2]);
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session s(world,assets,audio,false);
    Renderer renderer(window,world,assets/"hud.bin");
    FrameInterpolation blend;
    const auto& sc=s.scenario;
    auto frame=[&]() {
        renderer.frame(sc,s.flight,s.panel);
        std::vector<unsigned char> rgb(640*480*3);
        glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Movie readback failed");
        Sample values;
        for(size_t i=0;i<rgb.size();++i) {
            const int c=rgb[i];
            // Map the GL pixel centre back to the movie's top-down PAL canvas.
            const int row=479-int(i/(640*3));
            const int line=(2*row+1)*126/480;
            if(c && s.panel.screen==Screen::flight && sc.scriptedCamera() &&
               sc.entry==Scenario::Entry::none && (line<37 || line>=217))
                throw std::runtime_error("Light in a movie mask");
            values.peak=std::max(values.peak,c);
            values.nonzero+=c!=0;
            values.bright+=c>=64;
            values.sum+=c;
        }
        return values;
    };
    const int limit=expected+movie_tail_clocks;
    int last=0;
    for(int n=1;n<=4000;++n) {
        if(sc.source_clock()+50u>=unsigned(limit))blend.before_field(s);
        s.field(0);
        const int now=sc.source_clock();
        if(now+50<limit)continue;
        if(sc.cinematic_end_clock!=expected || sc.cinematic_fade_clock<expected+movie_fade_delay)
            throw std::runtime_error("Unexpected End or fade");
        const bool result=s.panel.screen==Screen::result;
        if(result!=(now>=limit))throw std::runtime_error("Wrong exit field");
        if(result && (!last || last>=limit || sc.result!=MissionResult::success))
            throw std::runtime_error("Missing final flight field");
        const auto sample=frame();
        std::cout<<n<<' '<<now<<' '<<int(s.panel.screen)<<' '<<sc.cinematic_fade_clock<<' '
                 <<movie_fade_intensity(now,sc.cinematic_fade_clock)<<' '
                 <<sample.peak<<' '<<sample.nonzero<<' '<<sample.bright<<' '<<sample.sum;
        if(result) {
            const auto eye=sc.scriptedView();
            auto guard=blend.apply(s,1./(now-last));
            if(blend.stats().blended || !eye || !sc.scriptedView() || eye->basis!=sc.scriptedView()->basis)
                throw std::runtime_error("Unexpected interpolation into replay panel");
            std::cout<<' '<<last<<'\n';
            return 0;
        }
        std::cout<<'\n';
        last=now;
    }
    throw std::runtime_error("Missing movie exit");
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
