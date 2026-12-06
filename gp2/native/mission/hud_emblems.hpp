#pragma once
#include <filesystem>
#include <memory>

namespace woj::mission {

// Resolution-independent HUD rendering of small, monochrome keyed materials.
// The private mission supplies the artwork. Each material keeps its own padding.
class HudEmblems {
public:
    explicit HudEmblems(const std::filesystem::path& mission_dir);
    ~HudEmblems();
    void load(int id,int width,int height,const unsigned char* rgba,const unsigned char* corrected);
    void draw(int id,int frame_width,int frame_height,int x,int y,int width,int height);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
