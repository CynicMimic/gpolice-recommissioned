// Offscreen retail reference driver. The two paths through a control trial
// start from the same libretro checkpoint and differ only in the port-1 pad.
#include <libretro.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace fs=std::filesystem;
namespace {
const char *bios,*cards;
unsigned pad=0,format=0,width=0,height=0;
unsigned long field=0;
std::map<std::string,std::string> variables;
std::vector<uint8_t> pixels;
void quiet(retro_log_level,const char*,...) {}
bool environment(unsigned command,void* info) {
    switch(command) {
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *static_cast<const char**>(info)=bios; return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *static_cast<const char**>(info)=cards; return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *static_cast<bool*>(info)=true; return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        static_cast<retro_log_callback*>(info)->log=quiet;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        format=*static_cast<retro_pixel_format*>(info);
        return format<=RETRO_PIXEL_FORMAT_RGB565;
    case RETRO_ENVIRONMENT_SET_VARIABLES:
        for(auto* v=static_cast<retro_variable*>(info);v->key;++v) {
            std::string spec(v->value);
            auto first=spec.find("; ");
            if(first!=std::string::npos) {
                first+=2;
                variables[v->key]=spec.substr(first,spec.find('|',first)-first);
            }
        }
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        auto* v=static_cast<retro_variable*>(info);
        const auto it=variables.find(v->key);
        v->value=it==variables.end()?nullptr:it->second.c_str();
        return v->value!=nullptr;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *static_cast<bool*>(info)=false;return true;
    default:return false;
    }
}
bool capture=false;
void video(const void* data,unsigned w,unsigned h,size_t pitch) {
    if(!capture || !data) return;
    if(!w || !h || w>2048 || h>1024) throw std::runtime_error("Invalid frame dimensions");
    width=w;height=h;pixels.resize(size_t(w)*h*3);
    auto dest=pixels.begin();
    for(unsigned y=0;y<h;++y) {
        const auto* line=static_cast<const uint8_t*>(data)+y*pitch;
        for(unsigned x=0;x<w;++x) {
            if(format==RETRO_PIXEL_FORMAT_XRGB8888) {
                uint32_t v;
                std::memcpy(&v,line+x*4,4);
                *dest++=uint8_t(v>>16);*dest++=uint8_t(v>>8);*dest++=uint8_t(v);
            } else {
                uint16_t v;
                std::memcpy(&v,line+x*2,2);
                const bool rgb565=format==RETRO_PIXEL_FORMAT_RGB565;
                unsigned r=(v>>(rgb565?11:10))&31,g=(v>>5)&(rgb565?63:31),b=v&31;
                *dest++=uint8_t((r<<3)|(r>>2));
                *dest++=uint8_t(rgb565?((g<<2)|(g>>4)):((g<<3)|(g>>2)));
                *dest++=uint8_t((b<<3)|(b>>2));
            }
        }
    }
}
std::vector<uint8_t> serialize() {
    std::vector<uint8_t> state(retro_serialize_size());
    if(state.empty() || !retro_serialize(state.data(),state.size())) throw std::runtime_error("Saving trial failed");
    return state;
}
#ifdef WOJ_LOADING_OBSERVER
#include "retail-loading-observer.hpp"
#endif
void command(const std::string& line) {
    std::istringstream input(line);
    std::string cmd,name;input>>cmd;
    if(cmd.empty() || cmd[0]=='#') return;
#ifdef WOJ_LOADING_OBSERVER
    if(cmd=="observe"){loading_observer.start(input);return;}
    if(cmd=="unobserve"){loading_observer.stop();return;}
#endif
    if(cmd=="run") {
        unsigned n; if(!(input>>n>>std::hex>>pad) || !n || n>1000000 || pad>65535)
            throw std::runtime_error("Invalid digital input");
        for(unsigned i=0;i<n;++i) {
            capture=i+2>=n;
#ifdef WOJ_LOADING_OBSERVER
            capture=capture||loading_observer.on();
#endif
            retro_run();++field;
#ifdef WOJ_LOADING_OBSERVER
            if(loading_observer.on())loading_observer.sample();
#endif
        }
    } else {
        if(!(input>>name) || name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_")!=std::string::npos)
            throw std::runtime_error("Invalid checkpoint name");
        if(cmd=="snap") {
            std::ofstream out(name+".ppm",std::ios::binary);
            out.exceptions(std::ios::failbit|std::ios::badbit);
            out<<"P6\n"<<width<<" "<<height<<"\n255\n";
            out.write(reinterpret_cast<const char*>(pixels.data()),pixels.size());
        } else if(cmd=="mark" || cmd=="ram") {
            const auto state=serialize();
            std::ofstream out(name+(cmd=="mark"?".state":".ram"),std::ios::binary);
            out.exceptions(std::ios::failbit|std::ios::badbit);
            if(cmd=="mark") {
                out.write(reinterpret_cast<const char*>(&field),sizeof(field));
                out.write(reinterpret_cast<const char*>(state.data()),state.size());
            } else {
                // The Beetle MAIN section stores the unchanged 2 MiB guest RAM.
                const std::string tag="MainRAM.data8";
                auto at=std::search(state.begin(),state.end(),tag.begin(),tag.end());
                if(at==state.end() || std::distance(at,state.end())<17+0x200000 || at[13]!=0 || at[14]!=0 || at[15]!=0x20 || at[16]!=0)
                    throw std::runtime_error("RAM section missing");
                out.write(reinterpret_cast<const char*>(&at[17]),0x200000);
            }
        } else if(cmd=="restore") {
            std::ifstream in(name+".state",std::ios::binary);in.exceptions(std::ios::failbit|std::ios::badbit);
            in.read(reinterpret_cast<char*>(&field),sizeof(field));
            std::vector<uint8_t> state{std::istreambuf_iterator<char>(in),{}};
            if(state.empty() || !retro_unserialize(state.data(),state.size())) throw std::runtime_error("Restoring trial failed");
        } else throw std::runtime_error("Unknown trial operation");
        std::cout<<cmd<<" "<<name<<" "<<field<<std::endl;
    }
}
}
int main(int argc,char** argv) {
    if(argc!=4) return 2;
    try {
        bios=argv[2];cards=argv[3];
        retro_set_environment(environment);retro_set_video_refresh(video);
        retro_set_input_poll([]{});
        retro_set_input_state([](unsigned p,unsigned d,unsigned,unsigned id)->int16_t{
            return !p && d==RETRO_DEVICE_JOYPAD && id<16 && (pad&(1u<<id));
        });
        retro_set_audio_sample([](int16_t,int16_t){});
        retro_set_audio_sample_batch([](const int16_t*,size_t n){return n;});
        retro_init(); retro_game_info game{argv[1],nullptr,0,nullptr};
        if(!retro_load_game(&game)) throw std::runtime_error("Cannot load PAL disc");
        retro_set_controller_port_device(0,RETRO_DEVICE_JOYPAD);
        std::string line;while(std::getline(std::cin,line)) command(line);
        retro_unload_game();retro_deinit();
    } catch(const std::exception& e) {std::cerr<<e.what()<<"\n";return 1;}
}
