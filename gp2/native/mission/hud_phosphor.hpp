#pragma once
#include <SDL_opengl.h>
#include <functional>
#include <memory>

namespace woj::mission {
class HudPhosphor {
public:
    HudPhosphor();
    ~HudPhosphor();
    void draw(GLuint white,int intensity,const std::function<void()>& ink);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    GLuint legacy_list_=0;
    bool checked_=false;
};
}
