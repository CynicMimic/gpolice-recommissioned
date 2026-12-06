#pragma once
// [Graphics] FrameQueue: how many drawn frames the graphics driver may hold
// before they reach the screen. See docs/FRAME-RATE.md.
//
// Drivers let the program run ahead of the GPU and the display, usually by two
// or three frames. With V-Sync each queued frame waits a whole refresh, so the
// picture is that much older when it appears. After every buffer swap this
// inserts a GL fence (ARB_sync) and, with a limit, waits until no more than
// limit-1 earlier frames are unfinished, so the next frame starts from fresh
// input. This is the usual "hard GPU sync" technique (RetroArch uses the
// same fences). Without a limit (`driver`) the fences only measure.
//
// "Finished" means the GPU has completed every command up to and including
// that frame's swap. It is not a measurement of light leaving the screen.
#include <SDL.h>
#include <SDL_opengl.h>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>

namespace woj::mission {

class FrameQueue {
public:
    // limit 1..3, or 0 for the driver's own queue. Needs the current context.
    // `now` returns seconds on the caller's monotonic clock.
    FrameQueue(int limit,std::function<double()> now);
    ~FrameQueue();
    FrameQueue(const FrameQueue&)=delete;
    FrameQueue& operator=(const FrameQueue&)=delete;
    bool available() const {return available_;}
    int limit() const {return available_?limit_:0;}
    const std::string& note() const {return note_;}

    struct Finished { std::uint64_t frame=0; double start=0,finished=0; };
    struct After {
        double waited=0;      // seconds blocked on fences
        int unfinished=0;     // submitted frames not yet finished after the wait
        std::vector<Finished> finished;   // frames seen finished during this call
    };
    // Immediately after SDL_GL_SwapWindow for frame `frame`, which started
    // drawing at `start`.
    After after_swap(std::uint64_t frame,double start);
    // Non-blocking: frames seen finished since the last call.
    std::vector<Finished> poll();
    int unfinished() const {return int(fences_.size());}
private:
    struct Fence { GLsync sync=nullptr; std::uint64_t frame=0; double start=0; };
    bool signalled(const Fence&,GLuint64 timeout_ns,bool flush);
    void retire_front(std::vector<Finished>&);
    int limit_=0;
    bool available_=false;
    std::string note_;
    std::function<double()> now_;
    std::deque<Fence> fences_;
    PFNGLFENCESYNCPROC fence_sync_=nullptr;
    PFNGLCLIENTWAITSYNCPROC client_wait_=nullptr;
    PFNGLDELETESYNCPROC delete_sync_=nullptr;
};

// "driver", "1 frame", "2 frames" …
std::string describe_frame_queue(int limit);

} // namespace woj::mission
