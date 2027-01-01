// native-artwork GP2_FOLDER: a program in the build folder finds the menu
// pictures, the HUD's police mark, the monitor pack and the window icon by
// itself, without WOJ_LAUNCHER (docs/WINDOWS.md#sequel-artwork).
#include "display.hpp"
#include "hud_police_mark.hpp"
#include "presentation.hpp"
#include "ui_art_pack.hpp"
#include <SDL.h>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
using namespace woj::mission;
namespace fs=std::filesystem;
namespace {
int failures=0;
void expect(bool good,const std::string& what) {if(!good) {++failures;std::cerr<<"FAIL "<<what<<'\n';}}
bool same(const fs::path& a,const fs::path& b) {
    std::ifstream x(a,std::ios::binary),y(b,std::ios::binary);
    std::error_code ec;
    if(!x || !y || fs::file_size(a,ec)!=fs::file_size(b,ec) || ec)return false;
    return std::equal(std::istreambuf_iterator<char>(x),{},std::istreambuf_iterator<char>(y));
}
}
int main(int argc,char** argv) {
    if(argc!=2) {std::cerr<<"usage: native-artwork GP2_FOLDER\n";return 2;}
    SDL_SetMainReady();
#ifdef _WIN32
    _putenv_s("WOJ_LAUNCHER","");
#else
    unsetenv("WOJ_LAUNCHER");
#endif
    const auto source=fs::u8path(argv[1]);
    std::ifstream list(source/"tools/release-ui.sha256");
    std::string digest,name;int pictures=0;
    while(list>>digest>>name) {
        const auto path=fs::u8path(name);
        ++pictures;
        const auto pack=path.lexically_relative(".local/ui").parent_path();   // empty for the police mark
        expect(same(ui_art::installed_pack({},pack)/path.filename(),source/path),
               "not found or out of date: "+name);
    }
    expect(pictures==13,"expected the twelve pictures and the police mark in release-ui.sha256");
    expect(presentation::menu_art_problem({}).empty(),presentation::menu_art_problem({}));
    expect(presentation::monitor_problem().empty(),presentation::monitor_problem());
    expect(!load_police_mark("no-such-mission").coverage.empty(),"the HUD's police mark was not found");
    bool window=false;
    if(!SDL_Init(SDL_INIT_VIDEO)) {
        try {
            woj::display::Settings settings;settings.fullscreen=false;
            woj::display::Window w("artwork",settings);
            window=true;
            for(const auto& note:w.notes())expect(note.find("icon")==std::string::npos,note);
        } catch(const std::exception& error) {std::cerr<<"no window, icon not checked: "<<error.what()<<'\n';}
        SDL_Quit();
    }
    if(failures)return 1;
    std::cout<<"PASS "<<pictures<<" pictures, the police mark among them, and the monitor pack found; window icon "<<(window?"loaded":"not checked")<<'\n';
    return 0;
}
