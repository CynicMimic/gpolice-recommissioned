// [Overlay] ShowFPS. Timing, layout and strokes follow the first game's
// src/render/fps_overlay.c (SHA-256 985d56da…3d2fc). See fps_counter.hpp.
#include "fps_counter.hpp"
#include "fps_glyphs.hpp"
#include <cstdlib>
#include <limits>

namespace woj::mission {
namespace {
// Frames per elapsed millisecond in tenths of a frame a second, rounded,
// without multiplying a large count before dividing (as the first game).
std::uint64_t rate_tenths(std::uint64_t frames,std::uint64_t elapsed) {
    const std::uint64_t whole=frames/elapsed,remainder=frames%elapsed;
    constexpr auto top=std::numeric_limits<std::uint64_t>::max();
    if(whole>top/10000)return top;
    const std::uint64_t result=whole*10000,part=(remainder*10000+elapsed/2)/elapsed;
    return part>top-result?top:result+part;
}
}

void FpsCounter::reset() {
    tracking_=ready_=false;
    epoch_ms_=previous_ms_=frames_=tenths_=0;
    label_="FPS --";
}

void FpsCounter::presented(bool counting,std::uint64_t now) {
    if(!counting) {reset();return;}
    const bool restart=!tracking_ || now<previous_ms_ || now-previous_ms_>gap_ms;
    if(restart) {
        reset();
        tracking_=true;epoch_ms_=previous_ms_=now;
        return;
    }
    ++frames_;
    const std::uint64_t elapsed=now-epoch_ms_;
    if(elapsed>=refresh_ms) {
        tenths_=rate_tenths(frames_,elapsed);
        label_="FPS "+std::to_string(tenths_/10)+"."+std::to_string(tenths_%10);
        ready_=true;++updates_;
        frames_=0;epoch_ms_=now;
    }
    previous_ms_=now;
}

std::optional<FpsLayout> fps_layout(int vx,int vy,int vw,int vh,std::size_t characters,int scale) {
    if(vx<0 || vy<0 || vw<320 || vw>8192 || vh<200 || vh>8192 || scale<1 || scale>32 || characters>64)
        return std::nullopt;
    constexpr int margin=8;
    const int width=int(characters)*6*scale,height=6*scale;
    if(width+margin>=vw || height+margin>vh)return std::nullopt;
    return FpsLayout{vx+vw-margin-width,vy+margin,width,height,scale};
}

std::vector<std::array<int,4>> fps_lines(const FpsLayout& layout,std::string_view label) {
    std::vector<std::array<int,4>> out;
    const int scale=layout.scale,thickness=((scale+2)/3*100+50)/100;
    int x=layout.x;
    const int y=layout.y;
    for(char c:label) {
        const unsigned ch=static_cast<unsigned char>(c);
        if(ch>=42 && ch<=90) {
            const auto glyph=fps_glyphs::text_glyphs[ch-42];
            for(unsigned j=0;j<glyph.count;++j) {
                const unsigned char* s=fps_glyphs::text_segments[glyph.first+j];
                const int x0=x+scale/2+(s[0]*scale+1)/2,y0=y+scale/2+(s[1]*scale+1)/2;
                const int x1=x+scale/2+(s[2]*scale+1)/2,y1=y+scale/2+(s[3]*scale+1)/2;
                const bool steep=std::abs(y1-y0)>std::abs(x1-x0);
                for(int k=0;k<thickness;++k) {
                    const int offset=k-thickness/2,ox=steep?offset:0,oy=steep?0:offset;
                    out.push_back({x0+ox,y0+oy,x1+ox,y1+oy});
                }
            }
        }
        x+=6*scale;
    }
    return out;
}

std::vector<std::array<int,2>> fps_pixels(const FpsLayout& layout,std::string_view label) {
    std::vector<std::array<int,2>> out;
    for(const auto& s:fps_lines(layout,label)) {
        int x=s[0],y=s[1];
        const int dx=std::abs(s[2]-x),sx=x<s[2]?1:-1,dy=-std::abs(s[3]-y),sy=y<s[3]?1:-1;
        for(int error=dx+dy;;) {
            out.push_back({x,y});
            if(x==s[2] && y==s[3])break;
            const int e2=2*error;
            if(e2>=dy){error+=dy;x+=sx;}
            if(e2<=dx){error+=dx;y+=sy;}
        }
    }
    return out;
}

} // namespace woj::mission
