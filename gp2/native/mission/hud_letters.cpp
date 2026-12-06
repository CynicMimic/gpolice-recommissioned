#include "hud_letters.hpp"
#include "fonts.hpp"
#include "graphics.hpp"
#include "hud_faces.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <tuple>

namespace woj::mission {
namespace {
enum class Face { kim, maz, segments };
struct Page {
    int width;
    std::vector<unsigned char> rgba;
    const unsigned char* at(int x,int y) const { return &rgba[4*(y*width+x)]; }
};
struct Tile {
    GLuint name=0;
    float left=0,top=0,width=0,height=0,u0=0,v0=0,u1=0,v1=0;
    bool empty=false;
};

int power_of_two(int n) {
    int size=1;
    while(size<n)size*=2;
    return size;
}
unsigned codepoint(unsigned char c) {
    switch(c) {
    case 0x85:return 0x2026;
    case 0x92:return 0x2019;
    case 0x96:return 0x2013;
    case 0x97:return 0x2014;
    default:return c;
    }
}
}

struct HudLetters::Impl {
    FT_Library library=nullptr;
    std::array<FT_Face,3> faces{};
    std::map<int,Page> pages;
    // The segmented digits share the Maz page. Include their source row and
    // the requested size, since typed panel and orbital cells share a page too.
    std::map<std::tuple<int,unsigned char,int,float,float>,Tile> tiles;
    int scale=0;

    Impl() {
        if(FT_Init_FreeType(&library))return;
        auto load=[&](Face face,const auto& bytes) {
            FT_New_Memory_Face(library,bytes,sizeof(bytes),0,&faces[unsigned(face)]);
        };
        load(Face::kim,hud_faces::kim);
        load(Face::maz,hud_faces::maz);
        load(Face::segments,hud_faces::segments);
    }
    void clear_tiles() {
        for(const auto& item:tiles)glDeleteTextures(1,&item.second.name);
        tiles.clear();
    }
    ~Impl() {
        clear_tiles();
        for(auto face:faces)if(face)FT_Done_Face(face);
        if(library)FT_Done_FreeType(library);
    }

    Tile raster(FT_Face face,unsigned char ch,const Page& page,int u,int v,int sw,int sh,
                float w,float h,bool bold,bool metal) const {
        // Locate the authored footprint inside this specific packed cell.
        // Only metrics and the segmented displays' row tints are sampled.
        // Coverage below comes exclusively from the TrueType outline.
        constexpr int pack_scale=4;
        const int sx=u*pack_scale,sy=v*pack_scale,cw=sw*pack_scale,ch_pixels=sh*pack_scale;
        int left=cw,right=0,top=ch_pixels,bottom=0;
        std::vector<std::array<int,4>> tint(ch_pixels);
        for(int j=0;j<ch_pixels;++j)for(int i=0;i<cw;++i) {
            const auto* pixel=page.at(sx+i,sy+j);
            if(pixel[3]<32)continue;
            left=std::min(left,i);right=std::max(right,i+1);
            top=std::min(top,j);bottom=std::max(bottom,j+1);
            if(metal) {
                for(int k=0;k<3;++k)tint[j][k]+=pixel[k];
                ++tint[j][3];
            }
        }
        if(left>=right || top>=bottom) {Tile blank;blank.empty=true;return blank;}
        FT_UInt index=FT_Get_Char_Index(face,codepoint(ch));
        if(!index)index=FT_Get_Char_Index(face,'?');
        if(FT_Load_Glyph(face,index,FT_LOAD_NO_SCALE|FT_LOAD_NO_HINTING|FT_LOAD_NO_BITMAP))return {};
        auto& shape=face->glyph->outline;
        if(bold)FT_Outline_Embolden(&shape,88);
        FT_BBox bounds{};
        FT_Outline_Get_CBox(&shape,&bounds);
        if(bounds.xMin>=bounds.xMax || bounds.yMin>=bounds.yMax)return {};

        Tile tile;
        tile.left=float(left)/cw;tile.top=float(top)/ch_pixels;
        tile.width=float(right-left)/cw;tile.height=float(bottom-top)/ch_pixels;
        const int pw=std::max(1,int(std::ceil(w*tile.width*scale)));
        const int ph=std::max(1,int(std::ceil(h*tile.height*scale)));
        FT_Outline_Translate(&shape,-bounds.xMin,-bounds.yMin);
        FT_Matrix matrix{FT_Fixed(std::lround(65536.*64*pw/(bounds.xMax-bounds.xMin))),0,
                         0,FT_Fixed(std::lround(65536.*64*ph/(bounds.yMax-bounds.yMin)))};
        FT_Outline_Transform(&shape,&matrix);
        std::vector<unsigned char> coverage(pw*ph);
        FT_Bitmap bitmap{};
        bitmap.width=pw;bitmap.rows=ph;bitmap.pitch=pw;bitmap.buffer=coverage.data();
        bitmap.pixel_mode=FT_PIXEL_MODE_GRAY;bitmap.num_grays=256;
        if(FT_Outline_Get_Bitmap(library,&shape,&bitmap))return {};

        // Power-of-two storage also works on the OpenGL 1.4 feature tier.
        // One transparent texel around the ink prevents clamp-to-edge streaks.
        const int tw=power_of_two(pw+2),th=power_of_two(ph+2);
        std::vector<unsigned char> rgba(tw*th*4,255);
        for(int i=0;i<tw*th;++i)rgba[4*i+3]=0;
        for(int j=0;j<ph;++j) {
            const auto& colour=tint[top+j*(bottom-top)/ph];
            for(int i=0;i<pw;++i) {
                auto* out=&rgba[4*((j+1)*tw+i+1)];
                if(metal && colour[3])for(int k=0;k<3;++k)out[k]=colour[k]/colour[3];
                out[3]=coverage[j*pw+i];
            }
        }
        glGenTextures(1,&tile.name);
        scene_gl::bind_texture(GL_TEXTURE_2D,tile.name);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,tw,th,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
        tile.u0=1.f/tw;tile.v0=1.f/th;tile.u1=float(pw+1)/tw;tile.v1=float(ph+1)/th;
        return tile;
    }
};

HudLetters::HudLetters():impl_(std::make_unique<Impl>()) {}
HudLetters::~HudLetters()=default;

void HudLetters::remember_page(int id,int width,const std::vector<unsigned char>& rgba) {
    if(id==4910 || id==4913 || id==fonts::panel || id==fonts::bold || id==fonts::instrument)
        impl_->pages.emplace(id,Page{width,rgba});
}

bool HudLetters::draw(int scale,unsigned char ch,int id,float x,float y,float w,float h,
                      int u,int v,int sw,int sh) {
    auto& state=*impl_;
    const auto page=state.pages.find(id);
    if(page==state.pages.end())return false;
    const bool metal=id==4913 && v>=30;
    const Face kind=metal?Face::segments:(id==4913 || id==fonts::instrument)?Face::maz:Face::kim;
    FT_Face face=state.faces[unsigned(kind)];
    if(!face)return false;
    if(state.scale!=scale){state.clear_tiles();state.scale=scale;}
    // Panel extensions also feed the narrow Corsair face, at a different
    // footprint. Distinguish their fitted advances for the pixel density.
    const auto key=std::make_tuple(id,ch,v,w,h);
    auto [it,created]=state.tiles.try_emplace(key);
    if(created)it->second=state.raster(face,ch,page->second,u,v,sw,sh,w,h,id==fonts::bold,metal);
    const auto& tile=it->second;
    if(!tile.name)return tile.empty;
    const float rx=x+w*tile.left,ry=y+h*tile.top,rw=w*tile.width,rh=h*tile.height;
    scene_gl::bind_texture(GL_TEXTURE_2D,tile.name);
    scene_gl::enable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    glTexCoord2f(tile.u0,tile.v0);glVertex2f(rx,ry);glTexCoord2f(tile.u1,tile.v0);glVertex2f(rx+rw,ry);
    glTexCoord2f(tile.u1,tile.v1);glVertex2f(rx+rw,ry+rh);glTexCoord2f(tile.u0,tile.v1);glVertex2f(rx,ry+rh);
    glEnd();
    scene_gl::disable(GL_TEXTURE_2D);
    return true;
}
}
