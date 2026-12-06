// Exercise extended text and picture overlays through the normal renderer. The
// strings below are controlled fixtures; the supplied images are private imports.
#include "session.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace woj::mission;
namespace fs=std::filesystem;
int main(int argc,char** argv) try {
    if((argc!=4 && argc!=5) || !std::getenv("WOJ_CONFIG"))return 2;
    const fs::path assets=argv[1],menus=argv[2],out=argv[3];
    fs::create_directories(out);
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    auto* window=SDL_CreateWindow("GP2 font check",0,0,960,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    Renderer renderer(window,world,assets/"hud.bin");
    auto& page=session.panel.frontend.emplace();
    page.assets=menus;page.image=-1;page.prompts=false;
    auto frame=[&] {
        renderer.frame(session.scenario,session.flight,session.panel);
        std::vector<unsigned char> data(960*720*3);
        glReadPixels(0,0,960,720,GL_RGB,GL_UNSIGNED_BYTE,data.data());
        return data;
    };
    if(argc==4) {
        page.text.push_back({"GRAPHICS SETUP",-1,48,true});
        const auto hd_heading=frame();
        page.settings_page=true;
        if(frame()!=hd_heading)throw std::runtime_error("Settings and root menu HD headings disagree");
        renderer.set_menu_fonts(false);
        const auto pal_heading=frame();
        if(pal_heading==hd_heading)throw std::runtime_error("Menu style did not change the settings heading");
        page.settings_page=false;
        if(frame()!=pal_heading)throw std::runtime_error("Settings and root menu PAL headings disagree");
        renderer.set_menu_fonts(true);
        page.text.clear();
        page.text.push_back({"?",80,50});
        const auto question=frame();
        page.text[0].text=" ";
        const auto blank=frame();
        for(char c:std::string("#$&*<>@\\^_`{|}~\x85\x92\x96")) {
            page.text[0].text=std::string(1,c);
            const auto actual=frame();
            if(actual==blank || actual==question)throw std::runtime_error("Missing menu symbol "+std::to_string(static_cast<unsigned char>(c)));
        }
        const std::string retail="Pilot\x92s log \x96 stand by\x85";
        const std::string native=u8"Pilot’s log – stand by…";
        page.text[0].text=retail;const auto from_disc=frame();
        page.text[0].text=native;
        if(frame()!=from_disc)throw std::runtime_error("PAL and UTF-8 menu punctuation disagree");
        page.text.clear();
        auto line=[&](std::string words,int y,fonts::Auxiliary style=fonts::Auxiliary::count) {
            page.text.push_back({std::move(words),48,float(y)});
            page.text.back().auxiliary=style;
        };
        line("Font coverage",18);
        line("# $ & * < > @ \\ ^ _ ` { | } ~",46);
        line(native,74);
        line(u8"BRIEF O0  #$&<>\\£",101,fonts::Auxiliary::briefing);
        line("ANGULAR # 50%",122,fonts::Auxiliary::password);
        line(u8"Map Kim   ëèéêç ûùü öòô ïîì ÿÖÇÄÅÉ",150,fonts::Auxiliary::orbital_narrow);
        line(u8"Map Kim   ëèéêç ûùü öòô ïîì ÿÖÇÄÅÉ",174,fonts::Auxiliary::orbital_bold);
        line("0123456789%",201,fonts::Auxiliary::segments);
        frame();renderer.capture(out/"specials.ppm");
        session.panel.frontend.reset();
        session.panel.screen=Screen::training;
        session.panel.tutorial=retail;
        const auto radio=frame();
        session.panel.tutorial=native;
        if(frame()!=radio)throw std::runtime_error("PAL and UTF-8 panel punctuation disagree");
        session.panel.tutorial="Pilot?s log ? stand by?";
        if(frame()==radio)throw std::runtime_error("HUD punctuation collapsed to question marks");
    }
    auto& pictures=session.panel.frontend.emplace();
    pictures.assets=menus;pictures.prompts=false;
    for(int id=12;id<=111;++id) {
        if(id>16 && id<22)continue;
        pictures.image=id;frame();renderer.capture(out/("picture-"+std::to_string(id)+".ppm"));
    }
    std::cout<<"PASS menu symbol draws, radio encodings, auxiliary and picture fixtures\n";
    return 0;
} catch(const std::exception& err) {std::cerr<<err.what()<<'\n';return 1;}
