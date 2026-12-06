// Compare the samples actually queued by the native mixer with the installed PCM.
#include "audio.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using woj::mission::MissionAudio;
namespace fs = std::filesystem;

static std::vector<int16_t> queued;
extern "C" int __wrap_SDL_QueueAudio(SDL_AudioDeviceID,const void* data,Uint32 bytes) {
    auto p=static_cast<const int16_t*>(data);
    queued.insert(queued.end(),p,p+bytes/2);
    return 0;
}

static void check(bool ok,const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}

struct Recording {
    std::vector<unsigned char> bytes;
    unsigned rate, frames, sustain=0;
    explicit Recording(const fs::path& path) {
        std::ifstream f(path,std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(f),{});
        check(bytes.size()>=12,"Missing recording");
        rate=gp_readonly_le32(bytes.data());
        frames=gp_readonly_le32(bytes.data()+8);
        if (rate==88200) {
            const auto* end=bytes.data()+bytes.size()-12;
            check(!std::memcmp(end,"SFX3",4),"Missing remaster footer");
            const auto original_rate=gp_readonly_le32(end+4), repeat=gp_readonly_le32(end+8);
            if (repeat!=UINT32_MAX) sustain=frames-repeat*(rate/original_rate);
            check(bytes.size()==24ULL+2ULL*(frames+sustain),"Wrong sustained extent");
        } else check(rate>=8000 && rate<=44100 && bytes.size()==12ULL+2ULL*frames,"Wrong PCM format");
    }
    double at(unsigned frame) const { return gp_readonly_sample(bytes.data()+12+2*size_t(frame)); }
};

static void compare(const Recording& r,double pitch,bool loop) {
    const unsigned length=r.frames+(loop?r.sustain:0);
    double cursor=0;
    for (size_t i=0;i<queued.size()/2;++i) {
        int16_t expected=0;
        if (cursor<length) {
            unsigned frame=static_cast<unsigned>(cursor);
            unsigned next=frame+1<length?frame+1:(loop?r.frames:frame);
            const double value=r.rate==88200?r.at(frame)+(r.at(next)-r.at(frame))*(cursor-frame):r.at(frame);
            expected=static_cast<int16_t>(value*.5);
            cursor+=pitch*r.rate/44100.;
            if (loop && cursor>=length) cursor=r.frames+std::fmod(cursor-length,r.sustain);
        }
        check(queued[2*i]==expected && queued[2*i+1]==expected,"Queued waveform differs from installed recording");
    }
}

int main(int argc,char** argv) try {
    if (argc!=3) return 2;
    check(SDL_Init(SDL_INIT_AUDIO)==0,"SDL audio init failed");
    const fs::path root=argv[1], menu=argv[2];
    {
        MissionAudio audio(root);
        audio.menu_sounds(menu);
        auto one_shot=[&](const fs::path& file,const char* key,bool speech,double pitch,int fields) {
            Recording r(file);
            audio.restart();
            queued.clear();
            check(audio.play(key,.5,speech,pitch)==double(r.frames)/r.rate,"Wrong cue duration");
            for (int j=0;j<fields;++j) audio.field(-1);
            compare(r,pitch,false);
        };
        one_shot(root/"briefing.pcm","briefing",true,1,30);
        one_shot(root/"debrief.pcm","debrief",true,1,30);
        one_shot(root/"radio-17.pcm","radio-17",true,1,125);
        one_shot(root/"weapon-1224.pcm","weapon-1224",false,216./256,150);
        one_shot(root/"engine.pcm","engine",false,1,70); // a one-shot never enters its stored sustain
        for (const char* key:{"move","select","back"}) {
            std::string name=std::string("menu-")+key;
            one_shot(menu/(std::string(key)+".pcm"),name.c_str(),false,1,30);
        }
        audio.select_remaster(false);
        for(const char* key:{"briefing","debrief","radio-17","weapon-1224","engine"})
            one_shot(root/"original"/(std::string(key)+".pcm"),key,true,1,35);
        one_shot(menu/"original"/"move.pcm","menu-move",false,1,30);
        audio.select_remaster(true);
        one_shot(menu/"move.pcm","menu-move",false,1,30);
        for (const char* key:{"engine","scene-1238","weapon-1261"}) {
            Recording r(root/(std::string(key)+".pcm"));
            check(r.sustain>0,"Missing sustained PCM");
            audio.restart();
            queued.clear();
            double pitch=1.1375;
            for (int j=0;j<230;++j) {
                if (!std::strcmp(key,"engine")) audio.player_engine(.5,.5,pitch);
                else if (!std::strcmp(key,"scene-1238")) audio.scene_loop(1,1238,.5,.5,pitch);
                else audio.cannon_loop(1261,.5,.5,pitch);
                audio.field(-1);
            }
            compare(r,pitch,true);
            const size_t before=queued.size();
            audio.pause(true);audio.field(-1);
            check(before==queued.size(),"Paused loop advanced");
            audio.pause(false);audio.field(-1);
            check(std::all_of(queued.begin()+before,queued.end(),[](int16_t x){return x==0;}),"Unrefreshed loop remained active");
        }
    }
    SDL_Quit();
    std::cout<<"PASS: original and remastered queued PCM for briefing, debrief, radio, explosion, three menu sounds, "
                "one-shot engine and three fractional-pitch sustained loops, pause and release.\n";
    return 0;
} catch (const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
