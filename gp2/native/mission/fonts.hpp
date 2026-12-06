#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace woj::mission::fonts {
constexpr int panel=20001, instrument=20002, body=20003, plot=20004, angular=20005, bold=20006;
enum class Auxiliary {briefing, password, orbital_narrow, orbital_bold, segments, count};

// Wrap menu copy using the same glyph advances as the frontend renderer.
constexpr float menu_copy_tracking=.75f;
float menu_body_width(std::string_view text,float tracking);
std::vector<std::string> menu_lines(std::string_view text,float max_width);

// Retail scripts carry single Windows-1252 bytes. Native strings and SDL
// binding labels can carry the same characters in UTF-8. Consume a complete
// valid UTF-8 scalar once, retaining single-byte PAL text otherwise.
inline std::string cells(std::string_view text) {
    std::string result;
    result.reserve(text.size());
    for(std::size_t i=0;i<text.size();) {
        const unsigned first=static_cast<unsigned char>(text[i++]);
        const unsigned n=first>=0xf0 && first<=0xf4?3:first>=0xe0 && first<=0xef?2:first>=0xc2 && first<=0xdf?1:0;
        if(!n || i+n>text.size()) {result+=char(first);continue;}
        unsigned scalar=first & (0x7f>>(n+1));
        unsigned j=0;
        for(;j<n;++j) {
            const unsigned byte=static_cast<unsigned char>(text[i+j]);
            if((byte&0xc0)!=0x80)break;
            scalar=(scalar<<6)|(byte&63);
        }
        if(j<n || (n==2 && scalar<0x800) || (n==3 && scalar<0x10000) ||
           scalar>0x10ffff || (scalar>=0xd800 && scalar<=0xdfff)) {result+=char(first);continue;}
        i+=n;
        switch(scalar) {
        case 0x2026:result+=char(0x85);break;
        case 0x2019:result+=char(0x92);break;
        case 0x2013:result+=char(0x96);break;
        case 0x2014:result+=char(0x97);break;
        default:result+=scalar<=255?char(scalar):'?';break;
        }
    }
    return result;
}
}
