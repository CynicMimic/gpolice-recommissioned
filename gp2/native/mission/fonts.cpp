#include "render.hpp"
#include "fonts.hpp"
#include <fstream>
#include <iostream>
#include <set>
#include <vector>

namespace woj::mission {
void Renderer::load_fonts(const std::filesystem::path& path,bool hd_hud_fonts) {
    std::ifstream in(path,std::ios::binary);
    if(!in) {std::cerr<<"[fonts] PAL fonts active. Launch with ./play to prepare the GP1 faces.\n";return;}
    std::set<unsigned> expected={10019,10117,10130,10133,10136,10139,10169,10172,10175,
        10210,10213,10216,10219,10267,10270,279,3865,3866,3867,3868,4910,4913,
        fonts::panel,fonts::instrument,fonts::body,fonts::plot,fonts::angular,fonts::bold};
    const auto page_count=expected.size();
    auto u16=[&] {unsigned char b[2]={};in.read(reinterpret_cast<char*>(b),2);return unsigned(b[0])+(unsigned(b[1])<<8);};
    auto u32=[&] {const unsigned lo=u16();return lo+(u16()<<16);};
    struct Page {unsigned id,w,h;std::vector<unsigned char> data;};
    std::vector<Page> pages;
    char magic[8]={};
    in.read(magic,8);
    const auto count=u32();
    if(std::string_view(magic,8)=="WOJFONT3" && count==expected.size()) {
        for(unsigned i=0;i<count;++i) {
            const unsigned id=u32(),w=u16(),h=u16();
            const unsigned width=id>=fonts::panel?128:id==10216?32:64;
            const unsigned height=id==10019 || id==10169 || id==10172?16:width;
            if(!in || !expected.erase(id) || w!=width || h!=height)break;
            Page page{id,w,h,std::vector<unsigned char>(w*h*4*4*4)};
            if(!in.read(reinterpret_cast<char*>(page.data.data()),page.data.size()))break;
            pages.push_back(std::move(page));
        }
    }
    if(pages.size()!=page_count || !expected.empty() || in.peek()!=EOF) {
        std::cerr<<"[fonts] Invalid font cache "<<path.u8string()<<". Using PAL fonts.\n";
        return;
    }
    // Validate every page before replacing any of the original textures.
    for(const auto& page:pages) {
        // Frontend atlases occupy their own ID range. Keep the PAL texture
        // alongside the remaster so a menu edit needs no disk read or upload.
        const bool menu_page=page.id>=10000 && page.id<20000;
        if(!hd_hud_fonts && !menu_page && page.id<fonts::panel)continue;
        if(menu_page && textures_.count(page.id)) {
            alternate_menu_fonts_[page.id]=textures_.at(page.id);
            textures_.erase(page.id);
        }
        if(page.id==fonts::panel) {
            // The typed atlas is left aligned. Measure its quarter-pixel ink
            // once so both the atlas and the outline renderer use its spacing.
            constexpr int scale=4, cell=8*scale;
            for(unsigned c=0;c<panel_advances_.size();++c) {
                const int x=(c%16)*cell,y=(c/16)*cell;
                int right=0;
                for(int j=0;j<cell;++j)for(int i=right;i<6*scale;++i) {
                    if(page.data[4*((y+j)*page.w*scale+x+i)+3]>=32)right=i+1;
                }
                panel_advances_[c]=right?float(right)/scale+1.f:3.f;
            }
        }
        hud_letters_.remember_page(page.id,page.w*4,page.data);
        auto& sprite=textures_[page.id];
        if(!sprite.name)glGenTextures(1,&sprite.name);
        scene_gl::bind_texture(GL_TEXTURE_2D,sprite.name);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,page.w*4,page.h*4,0,GL_RGBA,GL_UNSIGNED_BYTE,page.data.data());
        sprite.width=page.w;sprite.height=page.h;
    }
    remastered_fonts_=hd_hud_fonts;
    remastered_menu_fonts_=menu_fonts_available_=true;
    std::cerr<<"[fonts] GP1 menu fonts available; HUD lettering "<<(hd_hud_fonts?"remastered":"original")<<'\n';
}

void Renderer::set_menu_fonts(bool enhanced) {
    hd_menu_art_=enhanced;
    if(!menu_fonts_available_ || enhanced==remastered_menu_fonts_)return;
    for(auto& [id,alternate]:alternate_menu_fonts_)std::swap(textures_.at(id),alternate);
    remastered_menu_fonts_=enhanced;
}

void Renderer::hud_letter(unsigned char ch,int page,float x,float y,float w,float h,
                          int u,int v,int sw,int sh) const {
    const int scale=std::max({1,(layout_.frame.w+319)/320,(layout_.frame.h+251)/252});
    if(!presentation_.hd_instruments || !hud_letters_.draw(scale,ch,page,x,y,w,h,u,v,sw,sh))
        region(page,x,y,w,h,u,v,sw,sh);
}

// The two tight Corsair sheets have different row heights, especially at
// accented letters. Typed text uses baseline-aligned cells in each weight;
// original material UVs still address the rebuilt PAL sheets.
void Renderer::auxiliary_text(fonts::Auxiliary role,std::string_view text,float x,float y,float step,float height,bool right,bool hud) const {
    const auto cells=fonts::cells(text);
    if(right && !cells.empty())x-=step*(cells.size()-1);
    constexpr int pages[]={fonts::plot,fonts::angular,fonts::panel,fonts::bold};
    for(unsigned char ch:cells) {
        auto glyph=[&](int page,float gx,float gy,float gw,float gh,int u,int v,int sw,int sh) {
            if(hud)hud_letter(ch,page,gx,gy,gw,gh,u,v,sw,sh);
            else region(page,gx,gy,gw,gh,u,v,sw,sh);
        };
        if(role==fonts::Auxiliary::segments) {
            if(ch>='0' && ch<='9') {
                const int slot=(ch-'0'+9)%10;
                glyph(4913,x,y,step-.5f,height,8*(slot%8),30+14*(slot/8),8,13);
            } else if(ch=='%')glyph(4913,x,y+height*.22f,step-.5f,height*.55f,16,44,6,7);
            else if(ch=='-')glyph(4913,x,y,step-.5f,height,24,44,8,13);
        } else if(ch!=' ') {
            glyph(pages[std::size_t(role)],x,y,step-.5f,height,8*(ch%16),8*(ch/16),6,8);
        }
        x+=step;
    }
}
}
