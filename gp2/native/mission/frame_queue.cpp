// [Graphics] FrameQueue. See frame_queue.hpp and docs/FRAME-RATE.md.
#include "frame_queue.hpp"
#include <cstdlib>
#include <cstring>

namespace woj::mission {

std::string describe_frame_queue(int limit) {
    if(limit<=0)return "driver";
    return std::to_string(limit)+(limit==1?" frame":" frames");
}

FrameQueue::FrameQueue(int limit,std::function<double()> now):limit_(limit),now_(std::move(now)) {
    const char* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const bool core_sync=version && (std::atoi(version)>3 || (std::atoi(version)==3 && std::strlen(version)>2 && version[2]>='2'));
    if(core_sync || SDL_GL_ExtensionSupported("GL_ARB_sync")) {
        fence_sync_=reinterpret_cast<PFNGLFENCESYNCPROC>(SDL_GL_GetProcAddress("glFenceSync"));
        client_wait_=reinterpret_cast<PFNGLCLIENTWAITSYNCPROC>(SDL_GL_GetProcAddress("glClientWaitSync"));
        delete_sync_=reinterpret_cast<PFNGLDELETESYNCPROC>(SDL_GL_GetProcAddress("glDeleteSync"));
    }
    available_=fence_sync_ && client_wait_ && delete_sync_;
    if(!available_)note_="GL fences (ARB_sync) are unavailable; the driver keeps its own frame queue";
}

FrameQueue::~FrameQueue() {
    for(auto& f:fences_)if(f.sync)delete_sync_(f.sync);
}

bool FrameQueue::signalled(const Fence& f,GLuint64 timeout_ns,bool flush) {
    const GLenum r=client_wait_(f.sync,flush?GL_SYNC_FLUSH_COMMANDS_BIT:0,timeout_ns);
    return r==GL_ALREADY_SIGNALED || r==GL_CONDITION_SATISFIED || r==GL_WAIT_FAILED;
}

void FrameQueue::retire_front(std::vector<Finished>& out) {
    const Fence f=fences_.front();
    fences_.pop_front();
    out.push_back({f.frame,f.start,now_()});
    delete_sync_(f.sync);
}

std::vector<FrameQueue::Finished> FrameQueue::poll() {
    std::vector<Finished> out;
    while(available_ && !fences_.empty() && signalled(fences_.front(),0,false))retire_front(out);
    return out;
}

FrameQueue::After FrameQueue::after_swap(std::uint64_t frame,double start) {
    After a;
    if(!available_)return a;
    a.finished=poll();
    if(GLsync s=fence_sync_(GL_SYNC_GPU_COMMANDS_COMPLETE,0))fences_.push_back({s,frame,start});
    // Measuring alone never needs many: drop the oldest beyond eight.
    while(fences_.size()>8) {delete_sync_(fences_.front().sync);fences_.pop_front();}
    if(limit_>0) {
        const double began=now_();
        // Wait (in steps of up to 100 ms, at most one second in all) until
        // no more than limit-1 frames remain unfinished.
        while(int(fences_.size())>limit_-1) {
            bool done=false;
            for(int i=0;i<10 && !done;++i)done=signalled(fences_.front(),100'000'000,true);
            if(!done) {delete_sync_(fences_.front().sync);fences_.pop_front();continue;}
            retire_front(a.finished);
        }
        a.waited=now_()-began;
    }
    a.unfinished=int(fences_.size());
    return a;
}

} // namespace woj::mission
