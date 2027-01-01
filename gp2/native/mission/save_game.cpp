#include "debug_tools.hpp"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include "platform/windows_host_file.hpp"
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

namespace woj::debug {
namespace fs=std::filesystem;
namespace {
constexpr std::size_t max_bytes=4096;
struct Checksum {
    std::uint64_t value=14695981039346656037ull;
    void add(std::string_view s) {for(unsigned char c:s) {value^=c;value*=1099511628211ull;}}
    std::string text() const {std::ostringstream s;s<<std::hex<<std::setfill('0')<<std::setw(16)<<value;return s.str();}
};
std::string checksum(std::string_view s) {Checksum c;c.add(s);return c.text();}
// Opening a FIFO blocks before tellg() can reject it. A rename can also
// replace an unrelated special file occupying a quicksave or backup name.
void check_save_path(const fs::path& path) {
    const auto status=fs::symlink_status(path);
    if(fs::exists(status) && !fs::is_regular_file(status) &&
       !(fs::is_symlink(status) && fs::is_regular_file(path)))
        throw std::runtime_error("Save path is not a regular file");
}
std::string read_bytes(const fs::path& p,std::size_t limit=max_bytes) {
    check_save_path(p);
    std::ifstream in(p,std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("Cannot read save file: "+p.u8string());
    auto size=in.tellg();
    if(size<0 || size>std::streamoff(limit))throw std::runtime_error(limit==max_bytes?
        "Save file exceeds the 4 KiB limit":"Quicksave exceeds the size limit");
    std::string text(std::size_t(size),'\0');in.seekg(0);
    if(!in.read(text.data(),size))throw std::runtime_error("Cannot read complete save file");
    return text;
}

constexpr std::size_t quick_bytes=32u*1024*1024, quick_fields=50u*60*60*4;
constexpr std::string_view quick_header="woj-quick 1\n";
void validate_quick(const QuickFlight& save) {
    const auto& d=save.journal;
    if(save.checkpoint.empty() || save.checkpoint.find('\n')!=std::string::npos ||
       d.clip_start || d.clip_end>quick_fields || d.entries.size()!=d.clip_end+1)
        throw std::runtime_error("Invalid quicksave boundary");
    for(const auto& e:d.entries) {
        // At 400% sensitivity the largest accepted mouse report plus
        // full stick displacement fits in eight turns (controls_math.hpp).
        constexpr int look_limit=8*65536;
        if(e.in.pause || e.in.restart || e.in.back || e.in.pad>0x7fff || e.last_pad>0x7fff ||
           !(e.extent>=1 && e.extent<=8) || e.fov<0 || e.fov>120 ||
           e.in.look_yaw < -look_limit || e.in.look_yaw>look_limit ||
           e.in.look_pitch < -look_limit || e.in.look_pitch>look_limit)
            throw std::runtime_error("Invalid quicksave input");
        for(auto [slot,value]:e.ammo)
            if(slot<0 || slot>14 || value<0 || value>99)throw std::runtime_error("Invalid quicksave ammunition");
    }
}
// A private exclusive sibling, synchronized before rename: failures retain the old slot.
void atomic_write(const fs::path& path,const std::string& text) {
    check_save_path(path);
#ifdef _WIN32
    gp::host::atomic_write(path,text);
#else
    auto pattern=path.string()+".tmp-XXXXXX";
    std::vector<char> name(pattern.begin(),pattern.end());name.push_back(0);
    int fd=mkstemp(name.data());
    if(fd<0)throw std::runtime_error("Cannot create save: "+std::string(std::strerror(errno)));
    try {
        std::size_t at=0;
        while(at<text.size()) {
            auto n=::write(fd,text.data()+at,text.size()-at);
            if(n<0 && errno==EINTR)continue;
            if(n<=0)throw std::runtime_error("Cannot write save: "+std::string(std::strerror(errno)));
            at+=std::size_t(n);
        }
        if(fsync(fd)<0)throw std::runtime_error("Cannot synchronize save");
        const int closed=::close(fd);fd=-1;
        if(closed<0)throw std::runtime_error("Cannot close save");
        fs::rename(name.data(),path);
        // Best-effort directory sync after the atomic commit, not a false failure after success.
        int dir=::open(path.parent_path().c_str(),O_RDONLY|O_DIRECTORY);
        if(dir>=0) {fsync(dir);::close(dir);}
    } catch(...) {
        if(fd>=0)::close(fd);
        std::error_code ec;fs::remove(name.data(),ec);throw;
    }
#endif
}
}

std::string write_quick(const fs::path& path,const QuickFlight& save) {
    validate_quick(save);
    auto text=std::string(quick_header)+save.checkpoint+"\n"+demo_text(save.journal);
    const auto sum=checksum(text);
    text+="checksum "+sum+"\n";
    if(text.size()>quick_bytes)throw std::runtime_error("Quicksave exceeds the size limit");
    fs::create_directories(path.parent_path());
    atomic_write(path,text);
    return sum;
}
QuickFlight read_quick(const fs::path& path) {
    const auto text=read_bytes(path,quick_bytes);
    const std::string_view bytes(text);
    const auto start=bytes.find('\n',quick_header.size()),end=bytes.rfind("checksum ");
    const auto sum=checksum(bytes.substr(0,end));
    if(bytes.substr(0,quick_header.size())!=quick_header || start>=end || end==bytes.npos ||
       bytes.substr(end)!="checksum "+sum+"\n")
        throw std::runtime_error("Damaged or unsupported quicksave");
    const auto payload=bytes.substr(start+1,end-start-1);
    std::string error;
    auto demo=parse_demo(payload,error,true,quick_fields+1);
    if(!demo || demo_text(*demo)!=payload)throw std::runtime_error("Invalid quicksave journal");
    QuickFlight save{std::move(*demo),text.substr(quick_header.size(),start-quick_header.size()),sum};
    validate_quick(save);
    return save;
}

fs::path save_directory() {return demo_directory().parent_path()/"saves";}
fs::path save_slot(int slot) {
    // Slot 5 remains readable through the launcher for the earlier five-slot build.
    // New menu writes are limited to campaign_slot_count (four).
    if(slot<1 || slot>5)throw std::runtime_error("Save slot must be 1..5");
    return save_directory()/("campaign-"+std::to_string(slot)+".wojsave");
}
bool campaign_save_available(const mission::Session& s,std::string_view kind,int number) {
    return kind=="story" && number>=1 && number<=30 && !s.scenario.cinematic &&
           s.panel.screen==mission::Screen::result && s.scenario.result==mission::MissionResult::success;
}
campaign::Profile SavedGame::effective_profile() const {
    if(profile)return *profile;
    campaign::Profile p;p.new_game(1);p.complete_story(completed,false);
    return p;
}
std::string save_text(const SavedGame& s) {
    std::ostringstream out;
    out<<"woj-campaign "<<(s.profile?2:1)<<"\ncompleted "<<s.completed<<"\ncreated "<<std::quoted(s.created)<<'\n';
    if(s.profile)out<<"profile "<<std::quoted(campaign::encode(*s.profile))<<'\n';
    auto body=out.str();return body+"checksum "+checksum(body)+"\n";
}
SavedGame parse_save(std::string_view text) {
    auto fail=[](const char* why)->void {throw std::runtime_error(why);};
    if(text.substr(0,9)=="woj-save ")fail("Mid-mission saves are disabled; use a campaign save made after mission success");
    if(text.size()>max_bytes)fail("Save file exceeds the 4 KiB limit");
    const auto end=text.rfind("checksum ");
    if(end==text.npos || text.substr(end)!=std::string("checksum ")+checksum(text.substr(0,end))+"\n")
        fail("Save is damaged or incomplete (checksum)");
    std::istringstream in{std::string(text.substr(0,end))};
    std::string line,tag;SavedGame s;
    if(!std::getline(in,line) || (line!="woj-campaign 1" && line!="woj-campaign 2"))fail("Unsupported campaign save version");
    const bool with_profile=line=="woj-campaign 2";
    if(!(in>>tag>>s.completed) || tag!="completed" || s.completed<(with_profile?0:1) || s.completed>30)fail("Invalid completed mission");
    if(!(in>>tag>>std::quoted(s.created)) || tag!="created" || s.created.size()!=19)fail("Invalid save date");
    const std::string pattern="0000-00-00 00:00:00";
    for(std::size_t i=0;i<pattern.size();++i)
        if(pattern[i]=='0'?(s.created[i]<'0' || s.created[i]>'9'):s.created[i]!=pattern[i])fail("Invalid save date");
    if(with_profile) {
        std::string encoded;
        if(!(in>>tag>>std::quoted(encoded)) || tag!="profile")fail("Missing campaign profile");
        s.profile=campaign::decode(encoded);
        if(!s.profile->started)fail("Saved campaign has not started");
    }
    if(save_text(s)!=text)fail("Unrecognized campaign save data");
    return s;
}
SavedGame read_save(const fs::path& p) {return parse_save(read_bytes(p));}
void write_save(const fs::path& p,const SavedGame& s) {
    const auto text=save_text(s);
    parse_save(text); // Same validation on write as on load, before touching a slot.
    fs::create_directories(p.parent_path());
    if(fs::exists(p)) {
        const auto old=read_bytes(p);bool valid=true;
        try {parse_save(old);}catch(const std::exception&) {valid=false;}
        if(valid) {
            auto backup=p;
            backup+=".bak";
            atomic_write(backup,old);
        }
    }
    atomic_write(p,text);
}
} // namespace woj::debug
