// Synthetic menu and file checks. The host records dispatch without running a mission.
#include "main_menu.hpp"
#include "debug_tools.hpp"
#include "session.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sys/stat.h>
#include <unistd.h>

using namespace woj::mission;
using namespace woj::debug;
namespace fs=std::filesystem;
namespace {
ssize_t remaining=-1;
bool exhausted=false;
int checks=0;
void check(bool ok,const char* why) {
    if(!ok)throw std::runtime_error(why);
    ++checks;
}
std::string bytes(const fs::path& file) {
    std::ifstream in(file,std::ios::binary);
    if(!in)throw std::runtime_error("Missing fixture file");
    return {std::istreambuf_iterator<char>(in),{}};
}
woj::campaign::Profile fixture(int last) {
    woj::campaign::Profile profile;
    profile.new_game(1);
    for(int n=1;n<=last;++n) {
        woj::campaign::Performance result;
        result.seconds(n*60+3);
        profile.record_story(n,result);
        profile.complete_story(n,n==2);
    }
    return profile;
}
}
// Only the check target links this wrapper. Stop after a real partial write.
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" ssize_t __wrap_write(int fd,const void* data,size_t count) {
    if(remaining<0 || !count)return __real_write(fd,data,count);
    if(!remaining){exhausted=true;errno=ENOSPC;return -1;}
    const auto n=__real_write(fd,data,std::min(count,size_t(remaining)));
    if(n>0)remaining-=n;
    return n;
}

int main(int argc,char** argv)try {
    if(argc!=3 && argc!=4) {
        std::cerr<<"usage: woj-save-recovery-check CATALOGUE NEW_PRIVATE_DATA_DIR [PEER_SLOT]\n";
        return 2;
    }
    const fs::path menus=argv[1],data=argv[2];
    if(!data.is_absolute() || !fs::create_directory(data) || setenv("XDG_DATA_HOME",data.c_str(),1))
        throw std::runtime_error("Need a new private absolute data directory");
    const auto* config=std::getenv("WOJ_CONFIG");
    if(!config || !fs::path(config).is_absolute())throw std::runtime_error("Need a private WOJ_CONFIG");
    const auto text=bytes(config);
    auto settings=woj::display::parse(text).settings;
    auto bindings=woj::controls::parse(text).settings;
    if(SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
    select_opengl_version(settings.opengl_version);
    request_opengl_context();request_colour_depth();
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    auto* window=SDL_CreateWindow("Private save fixtures",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    validate_opengl_context();
    WorldData empty;
    Renderer renderer(window,empty,menus/"hud.bin",0,false,true);
    woj::controls::Controls controls(bindings,window);
    woj::campaign::Profile profile;
    std::string route,parent;
    int mission=0;
    bool briefing_missing=false;
    MainMenu::Host host;
    host.launch=[&](const auto& kind,int n,const auto& page) {
        if(briefing_missing)throw std::runtime_error("Briefing unavailable");
        route=kind;mission=n;parent=page;
    };
    host.sound=[](const auto&){};
    MainMenu menu(menus,profile,settings,bindings,host);
    auto field=[&](int step,bool confirm=false,bool back=false,bool load=false) {
        woj::controls::FieldInput input;
        input.player.confirm=confirm;input.player.back=back;input.load_game=load;
        woj::controls::Controls::Navigation nav;
        nav.step=step;
        menu.field(input,nav,controls,renderer);
    };
    auto accept=[&]{field(0,true);};
    auto down=[&]{field(1);};
    auto cancel=[&]{field(0,false,true);};
    auto shows=[&](const std::string& label,bool selected=false) {
        for(const auto& item:menu.view(controls).text)
            if(item.text==label && (!selected || item.colour==0xff3030))return true;
        return false;
    };
    auto notice=[&](const std::string& label,const char* page) {
        check(menu.state()=="notice" && shows(label),"unexpected save/load notice");
        accept();
        check(menu.state()==page,"notice returned to wrong menu");
    };
    auto full=[&](ssize_t allowed) {
        exhausted=false;remaining=allowed;
        accept();
        remaining=-1;
        check(exhausted && menu.state()=="notice" && !shows("Save successful"),"missing full-disk warning");
        accept();
        check(menu.state()=="save","failed save left slot menu");
    };
    const auto slot=save_slot(1),other=save_slot(2),dir=save_slot(3),pipe=save_slot(4);
    const fs::path backup=slot.string()+".bak";
    const auto old=fixture(2),next=fixture(6);
    fs::create_directories(save_directory());
    if(argc==3) {
        profile.new_game(1);
        menu.open();down();accept();
        check(menu.state()=="save" && shows("empty",true),"save menu before a completion");
        accept();notice("Complete a story mission before saving.","save");
        check(!fs::exists(slot),"premature save written");

        profile=old;
        full(7);
        check(!fs::exists(slot) && shows("empty",true),"first save leaked a partial file");
        accept();notice("Save successful","save");
        const auto first=bytes(slot);
        check(shows("used",true) && encode(read_save(slot).effective_profile())==encode(old),"first profile");
        profile=next;
        accept();
        check(menu.state()=="overwrite" && shows("No",true),"overwrite must default to No");
        accept();
        check(menu.state()=="save" && bytes(slot)==first && !fs::exists(backup),"No changed the slot");
        accept();down();cancel();
        check(menu.state()=="save" && bytes(slot)==first && !fs::exists(backup),"Back changed the slot");
        accept();down();full(7);
        check(bytes(slot)==first && !fs::exists(backup),"failed backup damaged current save");
        accept();down();full(ssize_t(first.size())+7);
        check(bytes(slot)==first && bytes(backup)==first,"failed replacement damaged current save");
        accept();down();accept();notice("Save successful","save");
        check(bytes(backup)==first && encode(read_save(slot).effective_profile())==encode(next),"retry or backup failed");

        const auto current=bytes(slot);
        std::ofstream(other,std::ios::binary)<<current.substr(0,current.size()-1);
        fs::create_directory(dir);
        if(mkfifo(pipe.c_str(),0600)!=0)throw std::runtime_error("Cannot create private save FIFO");
        alarm(5);
        for(const auto& path:{other,dir,pipe}) {
            down();
            check(shows("invalid",true),"invalid save left unmarked");
            if(path==other)continue;
            accept();down();accept();notice("Save path is not a regular file","save");
            check(shows("invalid",true) && encode(profile)==encode(next),"failed save changed selection or profile");
        }
        check(fs::is_directory(dir) && fs::is_fifo(pipe),"special save paths replaced");
        profile={};
        const auto before=encode(profile);
        menu.open();down();accept();
        for(int n=2;n<=4;++n) {
            down();accept();notice("No valid saved game in this slot.","load");
            check(shows("invalid",true) && encode(profile)==before && route.empty(),"invalid load changed state");
        }
        alarm(0);
        check(bytes(slot)==current && bytes(backup)==first,"neighbouring errors changed good saves");
        for(const auto& entry:fs::directory_iterator(save_directory()))
            check(entry.path().filename().string().find(".tmp-")==std::string::npos,"failed save left temporary file");
    } else {
        fs::copy_file(argv[3],slot);
        fs::copy_file(std::string(argv[3])+".bak",backup);
    }

    check(encode(read_save(backup).effective_profile())==encode(old),"previous generation lost");
    menu.open();down();accept();
    check(menu.state()=="load" && shows("used",true) && shows("Level 6  21:18"),"saved statistics");
    accept();
    check(menu.state()=="root" && encode(profile)==encode(next) && profile.unlocked(2,10),"profile or bonus lost");
    accept();accept();
    check(route=="story" && mission==7 && parent.empty(),"Continue route");
    route.clear();
    profile=old;
    menu.begin("Private briefing","story",3);
    field(0,false,false,true);cancel();
    check(menu.state()=="briefing" && encode(profile)==encode(old) && route.empty(),"briefing load cancellation");
    briefing_missing=true;
    field(0,false,false,true);accept();notice("Briefing unavailable","load");
    check(encode(profile)==encode(old) && route.empty(),"failed briefing load replaced the active campaign");
    cancel();
    check(menu.state()=="briefing" && encode(profile)==encode(old),"wrong campaign after returning to briefing");
    briefing_missing=false;
    field(0,false,false,true);accept();
    check(route=="story" && mission==7 && parent=="root" && encode(profile)==encode(next),"briefing load route");
    std::cout<<checks<<(argc==3?" menu save/recovery checks":" peer save/load checks")<<" passed\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"After "<<checks<<" checks: "<<e.what()<<'\n';
    return 1;
}
