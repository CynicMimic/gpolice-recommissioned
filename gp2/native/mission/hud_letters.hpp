#pragma once

#include <memory>
#include <vector>

namespace woj::mission {

// The existing font cache supplies ink placement and colour. FreeType renders
// the matching bundled outlines at the current HUD scale on the first use.
class HudLetters {
public:
    HudLetters();
    ~HudLetters();
    void remember_page(int id, int width, const std::vector<unsigned char>& rgba);
    bool draw(int scale, unsigned char ch, int page, float x, float y, float w, float h,
              int u, int v, int source_width, int source_height);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
