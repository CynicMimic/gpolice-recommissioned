#pragma once
#include <array>
#include <filesystem>
#include <vector>

namespace woj::mission {

struct PoliceMark {
    int width=0,height=0;
    std::vector<float> coverage;
};

// A private OEM loading silhouette can supply more outline samples than the
// PAL HUD tile. An empty result selects the mission's own material.
PoliceMark load_police_mark(const std::filesystem::path& mission_dir);

struct PoliceMarkFit {
    // Sample zero in either axis is centred at source coordinate -0.5.
    std::vector<float> field;
    std::array<float, 9> pal_x{};
    std::array<float, 5> pal_y{};
    float pal_orb_top = 0;
    float map_x(float source_x) const;
    float map_y(float source_y) const;
    float map_y(float source_x, float source_y) const;
};

PoliceMarkFit fit_police_mark(const PoliceMark& mark, int pal_width, int pal_height,
                             const unsigned char* pal_rgba);

}
