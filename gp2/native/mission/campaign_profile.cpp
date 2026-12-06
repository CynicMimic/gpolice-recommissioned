#include "campaign_profile.hpp"
#include <algorithm>
#include <cctype>
#include <sstream>
#include <stdexcept>

namespace woj::campaign {
namespace {
constexpr std::array<std::uint32_t,8> masks{0x3ff,0xff,0x7fff,0x3ffff,0x3ffff,0x3ffff,0x3ffff,0x3ffff};
// FRONT 8007a134 / table8007ff98. Columns2 and7 require the result bonus flag.
constexpr std::array<std::array<std::uint32_t,8>,30> story_unlocks{{
    {{0,0,0,24,0,0,0,0}},
    {{0,0,1024,96,0,0,0,0}},
    {{0,1,0,384,0,0,0,0}},
    {{2,0,4,1536,0,0,0,0}},
    {{4,0,0,6144,0,0,0,0}},
    {{0,2,2048,24576,0,0,0,0}},
    {{0,0,2,229376,0,0,0,0}},
    {{0,0,0,0,7,0,0,0}},
    {{0,4,1,0,24,0,0,0}},
    {{0,0,16,0,96,0,0,0}},
    {{8,0,0,0,384,0,0,0}},
    {{0,0,8,0,1536,0,0,0}},
    {{0,8,0,0,6144,0,0,7}},
    {{0,0,4096,0,24576,0,0,0}},
    {{0,0,64,0,229376,0,0,0}},
    {{16,0,0,0,0,7,0,0}},
    {{32,16,0,0,0,24,0,0}},
    {{0,0,128,0,0,96,0,0}},
    {{0,0,256,0,0,384,0,0}},
    {{64,0,0,0,0,1536,0,0}},
    {{0,32,32,0,0,6144,0,0}},
    {{0,0,0,0,0,24576,0,0}},
    {{0,0,512,0,0,229376,0,0}},
    {{128,0,0,0,0,0,7,56}},
    {{256,64,16384,0,0,0,24,0}},
    {{0,0,0,0,0,0,96,448}},
    {{0,0,0,0,0,0,384,7680}},
    {{0,0,0,0,0,0,3584,253952}},
    {{0,128,0,0,0,0,28672,0}},
    {{512,0,8192,0,0,0,229376,0}},
}};
constexpr std::array<std::string_view,31> passwords{
    "POLICE","OCTOPI","BRAINS","FINGER","BANANA","JUNGLE","VOODOO","SQUEAK","DUNDEE","TEAPOT","BUTTER","INDIGO","STROUD","ELIXIR","LIQUID","STAPLE","SHIRTS","APPLES","GADGET","TANUKI","SALADS","DUFFCO","PHONES","ASSERT","OXYGEN","JOYPAD","ACTIVE","MENACE","WINDOW","AGENDA","PLINTH"};
void validate(const Profile& p) {
    if(p.difficulty<0 || p.difficulty>2 || p.selected_story<1 || p.selected_story>31 || p.last_completed<0 || p.last_completed>30)
        throw std::runtime_error("Invalid campaign selection");
    for(auto n:p.story_limit)if(n<1 || n>31)throw std::runtime_error("Invalid campaign progress");
    for(unsigned i=0;i<masks.size();++i)if(p.database[i]&~masks[i])throw std::runtime_error("Invalid campaign unlock mask");
}
}
const char* difficulty_name(int n) {
    if(n<0 || n>2)throw std::runtime_error("Invalid PAL difficulty");
    return std::array<const char*,3>{"Easy","Normal","Hard"}[unsigned(n)];
}
int intermission_movie(int completed,bool no_failed) {
    // The caller has established mission success. OUTA follows final debrief
    // even when an optional objective failed (FRONT 8006937c).
    if(completed==30)return 9;
    if(!no_failed)return 0;
    constexpr std::array<int,8> after{4,5,11,16,17,20,24,25};
    const auto it=std::find(after.begin(),after.end(),completed);
    return it==after.end()?0:int(it-after.begin())+1;
}
int Profile::mission_limit() const {validate(*this);return story_limit[0];}
bool Profile::unlocked(int row,int index) const {
    return row>=0 && row<8 && index>=0 && index<32 && (database[unsigned(row)]&(std::uint32_t(1)<<index));
}
void Profile::new_game(int n) {
    (void)difficulty_name(n);difficulty=n;selected_story=1;started=true;
}
void Profile::complete_story(int n,bool bonus) {
    if(n<1 || n>30)throw std::runtime_error("Invalid completed story mission");
    validate(*this);started=true;selected_story=n+1;last_completed=n;
    story_limit[0]=std::max(story_limit[0],selected_story);
    // FRONT 8005fcc4: Hard advances Normal alongside Hard. The original
    // assigns Normal when the Hard frontier grows, even if Normal was higher.
    if(difficulty==2 && selected_story>story_limit[2])story_limit[1]=story_limit[2]=selected_story;
    else if(difficulty==1)story_limit[1]=std::max(story_limit[1],selected_story);
    for(unsigned i=0;i<database.size();++i)
        if(bonus || (i!=2 && i!=7))database[i]|=story_unlocks[unsigned(n-1)][i];
}
void Profile::complete_bonus(int n) {
    if(n<1 || n>15)throw std::runtime_error("Invalid bonus mission");
    // A bonus completion never advances the story selector.
}
void Profile::record_story(int number,const Performance& value) {
    if(number<1 || number>30 || difficulty<0 || difficulty>2)throw std::runtime_error("Invalid story performance selection");
    auto& saved=performance[std::size_t(difficulty*30+number-1)];
    const auto previous=saved.seconds();const auto flags=saved.bytes[10],opaque14=saved.bytes[14],opaque15=saved.bytes[15];
    saved=value;saved.bytes[10]=flags|0x80;saved.bytes[14]=opaque14;saved.bytes[15]=opaque15;
    if(previous && previous<saved.seconds())saved.seconds(previous);
    performance_present=true;
}
PerformanceSummary Profile::summary() const {
    PerformanceSummary out;int furthest=-1,winning=0;
    for(int d=0;d<3;++d)for(int n=0;n<30;++n)if(performance[d*30+n].completed()) {
        out.levels[d]=n+1;if(n>=furthest){furthest=n;winning=d;}
        if(d==2)out.seconds[d]+=performance[d*30+n].seconds();
    }
    if(winning==2)out.levels[0]=out.levels[1]=out.levels[2];
    else if(winning==1)out.levels[0]=out.levels[1];
    for(int d=0;d<2;++d)for(int n=0;n<out.levels[d];++n)
        for(int source=d;source<3;++source)if(performance[source*30+n].completed()) {out.seconds[d]+=performance[source*30+n].seconds();break;}
    return out;
}
int Profile::apply_password(std::string_view input) {
    std::string word(input);for(auto& c:word)c=char(std::toupper(static_cast<unsigned char>(c)));
    if(word=="UTOPIA") {database=masks;return 2;}
    auto it=std::find(passwords.begin(),passwords.end(),word);
    if(it==passwords.end())return 0;
    difficulty=1;started=true;selected_story=int(it-passwords.begin())+1;
    story_limit[1]=selected_story;
    story_limit[0]=std::max(story_limit[0],selected_story);
    return selected_story==31?3:1;
}
std::string encode(const Profile& p) {
    validate(p);std::ostringstream out;out<<(p.performance_present?"3:":"2:")<<int(p.started)<<':'<<p.difficulty<<':'<<p.selected_story<<':'<<p.last_completed;
    for(auto n:p.story_limit)out<<':'<<n;
    for(auto n:p.database)out<<':'<<n;
    if(p.performance_present) {constexpr char hex[]="0123456789abcdef";out<<':';for(const auto& record:p.performance)for(auto byte:record.bytes)out<<hex[byte>>4]<<hex[byte&15];}
    return out.str();
}
Profile decode(std::string_view input) {
    if(input.empty() || input.size()>4096)throw std::runtime_error("Invalid campaign state length");
    std::string text(input);std::replace(text.begin(),text.end(),':',' ');std::istringstream in(text);
    int version=-1,started=-1;Profile p;
    if(!(in>>version>>started>>p.difficulty>>p.selected_story) || (version!=2 && version!=3) || (started!=0 && started!=1) || !(in>>p.last_completed))throw std::runtime_error("Invalid campaign state");
    p.started=started!=0;
    for(auto& n:p.story_limit)if(!(in>>n))throw std::runtime_error("Invalid campaign progress");
    for(auto& n:p.database)if(!(in>>n))throw std::runtime_error("Invalid campaign unlocks");
    if(version==3) {
        std::string hex;if(!(in>>hex) || hex.size()!=2880)throw std::runtime_error("Invalid campaign performance length");
        auto nibble=[](char c)->unsigned {if(c>='0' && c<='9')return unsigned(c-'0');if(c>='a' && c<='f')return unsigned(c-'a'+10);throw std::runtime_error("Invalid campaign performance encoding");};
        std::size_t at=0;for(auto& record:p.performance)for(auto& byte:record.bytes){byte=std::uint8_t(nibble(hex[at])*16+nibble(hex[at+1]));at+=2;}
        p.performance_present=true;
    }
    validate(p);if(encode(p)!=input)throw std::runtime_error("Noncanonical campaign state");return p;
}
}
