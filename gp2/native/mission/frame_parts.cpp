#include "frame_parts.hpp"
#include <SDL.h>
#include <SDL_opengl.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

namespace woj::mission::frame_parts {
namespace {
using Clock=std::chrono::steady_clock;
Mode mode_=Mode::off;
std::array<bool,part_count> skipped_{};
bool any_skipped_=false;
Times times_{};
Clock::time_point last_{};
bool open_=false;
constexpr const char* names[part_count]={"queue","setup","sky","city","fields","traffic","craft",
    "fragments","shots","effects","cockpit","overlays","hud","post"};
}

const char* name(Part p) {return names[std::size_t(p)];}
Mode mode() {return mode_;}
bool skip(Part p) {return any_skipped_ && skipped_[std::size_t(p)];}

void configure() {
    if(const char* m=std::getenv("WOJ_FRAME_PARTS"); m && *m) {
        const std::string v=m;
        if(v=="cpu")mode_=Mode::cpu;
        else if(v=="finish")mode_=Mode::finish;
        else if(v!="off")std::cerr<<"[frame-parts] WOJ_FRAME_PARTS accepts off, cpu or finish; timing is off\n";
    }
    if(const char* list=std::getenv("WOJ_SKIP_PARTS"); list && *list) {
        std::stringstream in(list);
        std::string item;
        while(std::getline(in,item,',')) {
            if(item.empty())continue;
            bool known=false;
            for(std::size_t i=0;i<part_count;++i)if(item==names[i]) {skipped_[i]=true;any_skipped_=known=true;}
            if(!known)std::cerr<<"[frame-parts] WOJ_SKIP_PARTS: unknown part \""<<item<<"\" ignored\n";
        }
    }
    if(mode_!=Mode::off || any_skipped_) {
        std::cerr<<"[frame-parts] timing "<<(mode_==Mode::finish?"finish (glFinish at every part boundary)":
                                           mode_==Mode::cpu?"cpu":"off")<<"; skipped parts:";
        bool none=true;
        for(std::size_t i=0;i<part_count;++i)if(skipped_[i]) {std::cerr<<' '<<names[i];none=false;}
        std::cerr<<(none?" none":"")<<" (benchmark only)\n";
    }
}

void begin_frame() {
    if(mode_==Mode::off)return;
    times_={};
    // Finish mode: wait for the previous frame here so its GPU work is not
    // charged to this frame's first part.
    if(mode_==Mode::finish) {
        const auto before=Clock::now();
        glFinish();
        times_[std::size_t(Part::queue)]=std::chrono::duration<double>(Clock::now()-before).count();
    }
    last_=Clock::now();open_=true;
}

void mark(Part p) {
    if(mode_==Mode::off || !open_)return;
    if(mode_==Mode::finish)glFinish();
    const auto now=Clock::now();
    times_[std::size_t(p)]+=std::chrono::duration<double>(now-last_).count();
    last_=now;
}

Times take() {
    const auto out=times_;
    times_={};open_=false;
    return out;
}

} // namespace woj::mission::frame_parts
