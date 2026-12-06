#pragma once
// Where each layer of a frame goes on the drawable. See docs/DISPLAY.md.
//
// The original game composes a 4:3 PAL picture: a 320x252 canvas for the HUD,
// text and 2D overlays, and a 3D projection that covers the same frame. The
// "frame" rectangle below is that picture on the host drawable. Widescreen
// gameplay keeps the frame's vertical scale and widens only the 3D scene
// (Hor+), so projected targets, the cockpit and HUD markers stay aligned and
// the HUD keeps its proportions in the centred frame.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace woj::mission {

// OpenGL window coordinates: origin at the bottom-left of the drawable.
struct ViewRect {
    int x=0, y=0, w=0, h=0;
    bool operator==(const ViewRect& o) const {return x==o.x && y==o.y && w==o.w && h==o.h;}
};

struct DisplayLayout {
    ViewRect output;   // cleared and captured region
    ViewRect frame;    // the original 4:3 picture: 320x252 canvas units
    ViewRect scene;    // 3D viewport
    double extend=1;   // horizontal Hor+ factor: scene width / (4:3 width at scene height)
};

// Original Screen Adjust uses offsets in the 512x256 front-end raster.
// Move every picture layer together, retaining the drawable/capture bounds.
// Positive Y means down on that raster, opposite OpenGL window coordinates.
inline DisplayLayout screen_adjusted(DisplayLayout l,int x,int y) {
    const int dx=int(std::lround(std::clamp(x,-10,10)*l.frame.w/512.0));
    const int dy=-int(std::lround(std::clamp(y,-10,10)*l.frame.h/256.0));
    l.frame.x+=dx;l.frame.y+=dy;l.scene.x+=dx;l.scene.y+=dy;
    return l;
}

// Source99 rule, kept bit-for-bit for AspectRatio=4:3 and narrow windows.
inline ViewRect fit_4_3(int w,int h) {
    const int vw=std::min(w,h*4/3), vh=vw*3/4;
    return {(w-vw)/2,(h-vh)/2,vw,vh};
}

inline DisplayLayout original_layout(int w,int h) {
    DisplayLayout l;
    l.frame=fit_4_3(w,h);l.output=l.frame;l.scene=l.frame;
    return l;
}

// AspectRatio=auto gameplay. Wider than 4:3: the scene fills the drawable and
// the frame is the centred 4:3 column of full height. Narrower: letterboxed.
inline DisplayLayout widescreen_layout(int w,int h) {
    DisplayLayout l;
    l.output={0,0,w,h};
    if(std::int64_t(w)*3<=std::int64_t(h)*4) {
        l.frame=fit_4_3(w,h);l.scene=l.frame;
        return l;
    }
    const int fw=int(std::lround(h*4.0/3));
    l.frame={(w-fw)/2,0,fw,h};
    l.scene={0,0,w,h};
    l.extend=w/(h*4.0/3);
    return l;
}

// Fits the canvas rectangle [x0,x1]x[y0,y1] (320x252 canvas units, y down) as
// large as possible inside the drawable at its original display aspect, and
// returns the 4:3 frame that places it there. The frame can extend past the
// drawable; anything outside the canvas rectangle is masked or black.
inline ViewRect fit_canvas_rect(int w,int h,double x0,double y0,double x1,double y1) {
    // Canvas units are not square: 320 across and 252 down fill a 4:3 picture.
    const double aspect=(x1-x0)*252*4/((y1-y0)*320*3);
    double rw=w, rh=w/aspect;
    if(rh>h) {rh=h;rw=h*aspect;}
    const double fw=rw*320/(x1-x0), fh=fw*3/4;
    const double left=(w-rw)/2-x0*fw/320;
    const double top=(h-rh)/2-y0*fh/252;            // distance from the drawable top
    return {int(std::lround(left)),int(std::lround(h-top-fh)),int(std::lround(fw)),int(std::lround(fh))};
}

// Database movies rendered in engine show canvas rows 37..216 (see Renderer::frame).
inline constexpr double cinematic_top=37, cinematic_bottom=217;
inline DisplayLayout cinematic_layout(int w,int h) {
    DisplayLayout l;
    l.output={0,0,w,h};
    l.frame=fit_canvas_rect(w,h,0,cinematic_top,320,cinematic_bottom);
    l.scene=l.frame;
    return l;
}

// The PAL intro and ending videos are 320x192 pictures drawn at canvas (3,31).
inline constexpr double video_left=3, video_top=31, video_right=323, video_bottom=223;
inline ViewRect video_frame(int w,int h) {
    return fit_canvas_rect(w,h,video_left,video_top,video_right,video_bottom);
}

// HUD and overlay line widths in drawable pixels. Thin keeps source99's
// one-pixel lines; scaled draws one PAL row per line at the frame's scale.
inline float hud_line_width(const DisplayLayout& l,bool scaled) {
    return scaled ? float(std::max(1L,std::lround(l.frame.h/252.0))) : 1.f;
}
inline float tracer_line_width(const DisplayLayout& l,bool scaled) {
    return scaled ? float(std::max(2L,std::lround(l.frame.h/360.0))) : 2.f;
}

} // namespace woj::mission
