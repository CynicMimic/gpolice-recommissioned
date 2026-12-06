#pragma once
#include <cstdint>

namespace woj::frontend {
// The three earlier world poses and the leading pose belong to one exposure.
// Saved colours are raw scene samples; no previously blurred frame feeds back.
class FlightExposure {
public:
    enum class Sample { near, highlights, middle, present };
    FlightExposure()=default;
    FlightExposure(const FlightExposure&)=delete;
    FlightExposure& operator=(const FlightExposure&)=delete;
    ~FlightExposure();
    bool prepare(int width,int height);
    void compose(Sample,int x,int y,int width,int height);
private:
    unsigned textures_[2]{};
    int tw_=0,th_=0,width_=0,height_=0;
};
// PAL framebuffer feedback, applied after the game HUD and before host overlays.
// Own this object inside the lifetime of the current OpenGL context.
class Blur {
public:
    Blur()=default;
    ~Blur();
    Blur(const Blur&)=delete;
    Blur& operator=(const Blur&)=delete;
    void reset();
    // Rectangle is in drawable pixels, with OpenGL's bottom-left origin.
    // field is the logical simulation field; repeated presents never accumulate.
    void composite(int x,int y,int width,int height,std::uint64_t field,
                   bool enabled,bool shock=false);
private:
    unsigned textures_[2]{};
    int x_=0,y_=0,width_=0,height_=0,texture_width_=0,texture_height_=0;
    unsigned pending_=0,history_=1;
    std::uint64_t field_=0;
    bool pending_valid_=false,history_valid_=false;
};
}
