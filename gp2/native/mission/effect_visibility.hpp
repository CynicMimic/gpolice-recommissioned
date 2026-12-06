#pragma once
#include "steering.hpp"
#include <algorithm>
#include <cmath>
namespace woj::mission {
// The simulation reconstructs the preceding field's drawable classification;
// presentation frequency must not change effect clocks or random consumption.
struct EffectView {
    steering::View urban;
    steering::OrbitalView orbital;
    bool space=false;
    bool visible(steering::Vector position,int radius) const {
        if(space){int depth=0;return orbital.classify(position,radius,depth)!=0;}
        return urban.drawable_visible(position,radius);
    }
};
// Hor+ widening shared by the presentation-only effect view and, with
// [Display] GameplayView = auto, the gameplay views (docs/DISPLAY.md).
// The urban classifier's horizontal row scale 13107 gives tan 0.64, the 4:3
// display edge; dividing it by the factor gives the displayed edge.
inline int urban_horizontal_scale(double extend) {
    return extend>1 ? int(std::lround(13107/extend)) : 13107;
}
// [Camera] FOVDegrees widens both axes by `fov` (field_of_view.hpp); the urban
// classifier's vertical row 16384 gives tan 0.512, the original top/bottom edge.
inline int urban_vertical_scale(double fov) {
    return fov>1 ? int(std::lround(16384/fov)) : 16384;
}
// The orbital classifier is a 45-degree cone (tan 1), wider than the 4:3
// display (GP3DSP half-width 256 over 425, tan 0.602). Its horizontal row
// shrinks only once the displayed edge passes 45 degrees, above about 2.2:1.
inline double orbital_horizontal_scale(double extend) {
    constexpr double displayed=256.0/425;
    return std::min(1.0,1/(displayed*std::max(1.0,extend)));
}
// Vertically the orbital display reaches tan 127/(425*2968/4096) = 0.412, so a
// wider FOV narrows the 45-degree row only beyond a scale of about 2.4.
inline double orbital_vertical_scale(double fov) {
    constexpr double displayed=127/(425.0*2968/4096);
    return std::min(1.0,1/(displayed*std::max(1.0,fov)));
}
inline void widen_orbital(steering::OrbitalView& view,double extend,double fov=1) {
    const double scale=orbital_horizontal_scale(extend*std::max(1.0,fov));
    if(scale<1)for(int i=0;i<3;++i)view.projection[i]=std::int16_t(std::lround(view.projection[i]*scale));
    const double vertical=orbital_vertical_scale(fov);
    if(vertical<1)for(int i=3;i<6;++i)view.projection[i]=std::int16_t(std::lround(view.projection[i]*vertical));
}
// Civilian spawn search (GP3DGR 800c7964) rejects tiles within 100,000 units
// whose direction lies inside a 45-degree cone ahead: Q14 cosine 0x2d41. The
// 4:3 frustum corner is atan(sqrt(0.64^2+0.512^2)) = 39.33 degrees, so the
// original keeps a 5.67-degree margin. A wider display keeps the same margin
// beyond its own corner; the cone never becomes narrower than the original.
inline int civilian_spawn_cone(double extend,double fov=1) {
    constexpr int original=0x2d41;
    if(extend<=1 && fov<=1)return original;
    extend=std::max(1.0,extend);fov=std::max(1.0,fov);
    constexpr double pi=3.14159265358979323846;
    const double margin=pi/4-std::atan(std::hypot(0.64,0.512));
    const double corner=std::atan(std::hypot(0.64*extend*fov,0.512*fov));
    return std::min(original,int(std::lround(16384*std::cos(corner+margin))));
}
// Asteroid sector culling (asteroid.cpp in_view) tests the sector sphere
// against the 4:3 side planes, normal (14067, -8473)/16384: tan 0.602.
struct SectorPlane {int a=-8473,b=14067;};
inline SectorPlane asteroid_sector_plane(double extend) {
    if(extend<=1)return {};
    const double angle=std::atan(8473.0/14067*extend);
    return {-int(std::lround(16384*std::sin(angle))),int(std::lround(16384*std::cos(angle)))};
}
// `extend` > 1 builds the presentation-only Hor+ view used for widescreen side
// areas (docs/DISPLAY.md). The urban classifier matches the 4:3 display
// (horizontal tan 0.64), so its horizontal row scale 13107 is divided by the
// factor. The orbital classifier is already a 45-degree cone, wider than the
// displayed 31 degrees, so it widens only once the display exceeds it.
// `fov` > 1 is a wider [Camera] FOVDegrees view; it widens both axes.
inline EffectView effect_view(steering::Vector eye,const steering::Matrix& body,bool space,double extend=1,double fov=1) {
    EffectView view;view.space=space;
    if(space) {
        view.orbital=steering::orbital_view(body,eye);
        widen_orbital(view.orbital,extend,fov);
    } else {
        steering::Matrix camera;
        for(int i=0;i<3;++i)for(int j=0;j<3;++j)camera[3*i+j]=body[3*j+i];
        view.urban=steering::projected_view(eye,camera,{urban_horizontal_scale(extend*std::max(1.0,fov)),
                                                        urban_vertical_scale(fov),8388},110000,0);
    }
    return view;
}
}
