#pragma once

#include <SDL_opengl.h>
#include <array>
#include <cstdint>
#include <fstream>
#include <vector>

namespace woj::mission {

// Optional animation of the room surrounding the interactive CRT glass.
// The caller selects the texture unit and restores GL state after compositing.
class RoomMotion {
public:
    RoomMotion()=default;
    RoomMotion(const RoomMotion&)=delete;
    RoomMotion& operator=(const RoomMotion&)=delete;
    ~RoomMotion();
    bool bind_frame(double seconds);
private:
    static constexpr int width=1280,height=550,frames=384,rate=24;
    static constexpr unsigned plane_size=width*height*3;
    bool open();
    bool attempted_=false;
    GLuint texture_=0;
    int current_=-1;
    std::ifstream input_;
    std::array<std::streamoff,frames+1> offsets_{};
    std::vector<unsigned char> packed_,pixels_;
};
}
