#pragma once
#include <SDL.h>
#include <SDL_opengl.h>
#include <filesystem>

namespace woj::mission {

// A loading frame can be presented before there is a mission, world or scene renderer.
// Construct, draw and destroy on the owning thread with the SDL GL context current.
class LoadingArt {
public:
    LoadingArt(const std::filesystem::path& menu_assets, int picture,bool orbital=false,bool hd_emblem=true);
    LoadingArt(const LoadingArt&) = delete;
    LoadingArt& operator=(const LoadingArt&) = delete;
    ~LoadingArt();
    void draw(SDL_Window* window, float progress, int screen_x=0, int screen_y=0);
    bool high_resolution() const { return high_resolution_; }

private:
    bool upload(const unsigned char*, int width, int height, bool rgba, bool filtered);
    void load(int display_height);
    std::filesystem::path original_, master_;
    int picture_;
    bool orbital_;
    Uint64 started_;
    int level_=-1;
    bool high_resolution_=false;
    GLuint texture_=0;
    float u0_=0, v0_=0, u1_=1, v1_=1;
};

} // namespace woj::mission
