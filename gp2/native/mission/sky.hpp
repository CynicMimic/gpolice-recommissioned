#pragma once

#include "flight.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace woj::mission {

struct SteeringTables;

struct SpaceStar {
    std::int16_t x, y, z;
    std::uint8_t r, g, b, padding;
};

struct SpacePart {
    struct Detail { int model, threshold; unsigned variant; };
    Vec3 position;
    std::array<short,9> matrix;
    std::vector<Detail> lods;
};

struct SpaceScenery {
    Vec3 center;
    int radius;
    std::vector<std::vector<SpacePart>> compounds;
};

// extend > 1 widens the horizontal test for Hor+ widescreen presentation.
// fov > 1 widens both tests for a wider [Camera] FOVDegrees.
inline constexpr double orbital_far=20000000;
double orbital_draw_limit(const std::vector<SpaceScenery>&,Vec3 eye,bool unlocked);
bool space_region_visible(const SpaceScenery& region, Vec3 eye, double yaw, double pitch, double roll, double extend=1, double fov=1,double far=orbital_far);
unsigned space_detail(const std::vector<SpacePart>& compound, Vec3 eye);
void apply_space_transform(const SpacePart& part);

struct DustMotion {
    std::uint32_t clock{};
    std::array<int,3> velocity{}; // GP3DSP relative motion, Q8 per source tick
    int forward{}; // signed Corsair surge, not the sector's Z velocity
    const CorsairMotion::Matrix* basis=nullptr;
};

class SpaceDust {
    friend struct SpaceDustProbe;
    struct Particle {
        Vec3 position{};
        std::uint32_t clock{};
        std::array<std::uint8_t,3> fraction{};
        bool active = false;
        void move(const DustMotion&);
    };
    std::array<Particle,200> particles_{};
    struct Pixel {int x,y,brightness;};
    static bool project(CorsairMotion::Vector view,int forward,Pixel& pixel);
    std::array<Pixel,50> pixels_{};
    std::array<std::uint8_t,50> pixel_particle_{}; // which particle each pixel shows
    std::size_t count_=0;
    unsigned random_ = 0;
    double extent_ = 1;   // presentation only
    double fov_ = 1;      // [Camera] FOVDegrees scale; 1 is the original projection
public:
    // Widescreen keeps dust alive across the widened view (1 = original 4:3).
    void set_horizontal_extent(double extent) {extent_ = extent < 1 ? 1 : extent;}
    void set_fov(double fov) {fov_ = fov < 1 ? 1 : fov;}
    void advance(const SteeringTables& tables, Vec3 eye, double yaw, double pitch, double roll,
                 const DustMotion& motion = {});
    void advance(const SteeringTables& tables, Vec3 eye, double yaw, double pitch, double roll,
                 unsigned& random, const DustMotion& motion = {});
    bool original_projection() const { return extent_==1 && fov_==1; }
    std::size_t count() const {return count_;}
    const auto& drawn_slots() const {return pixel_particle_;}
    // [Graphics] FrameRate: the same particles seen from a view between two
    // fields. Presentation only: no particle is created, moved or retired, and
    // the dust's random sequence is untouched. See docs/FRAME-RATE.md.
    void reproject(Vec3 eye, double yaw, double pitch, double roll);
    void draw(double extend=1) const;
};

void draw_space_stars(const std::vector<SpaceStar>& stars, double yaw, double pitch, double roll, double extend=1, double fov=1);

} // namespace woj::mission
