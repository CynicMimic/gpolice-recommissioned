#include "palette_gamma.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
std::array<unsigned char,64> gamma_palette_table(int adjustment) {
    if(adjustment < -4 || adjustment > 10)throw std::invalid_argument("Gamma adjustment outside -4..10");
    // OEM 428E37/493974: round the gamma parameter to float, evaluate the
    // 16-bit transfer table, then take its top six bits with a one-unit floor.
    const float gamma=float(double(adjustment+10)*double(0.1f)+0.01);
    std::array<unsigned char,64> table{};
    for(unsigned c=0;c<64;++c) {
        const unsigned value=adjustment ? std::max(1u,unsigned(65535*std::pow(double(c)/64,1./gamma))>>10) : c;
        table[c]=static_cast<unsigned char>((value<<2)|(value>>4));
    }
    return table;
}
std::uint64_t gamma_fingerprint(const unsigned char* data,std::size_t size) {
    std::uint64_t value=0xcbf29ce484222325ULL;
    for(std::size_t i=0;i<size;++i)value=(value^data[i])*0x100000001b3ULL;
    return value;
}
PaletteGamma::PaletteGamma(const std::filesystem::path& path,int adjustment)
    : adjustment_(adjustment),table_(gamma_palette_table(adjustment)) {
    if(!adjustment_)return;
    try {
        std::ifstream in(path,std::ios::binary);
        auto read=[&](void* target,std::size_t size) {
            if(!in.read(static_cast<char*>(target),std::streamsize(size)))throw std::runtime_error("missing or incomplete metadata");
        };
        auto u32=[&]() { unsigned char b[4];read(b,4);return std::uint32_t(b[0])|(std::uint32_t(b[1])<<8)|(std::uint32_t(b[2])<<16)|(std::uint32_t(b[3])<<24); };
        char magic[8];read(magic,8);
        if(std::memcmp(magic,"WOJGAM1\0",8))throw std::runtime_error("unrecognised metadata");
        const auto count=u32();
        if(!count || count>8192)throw std::runtime_error("invalid mask count");
        std::size_t total=0;
        for(unsigned i=0;i<count;++i) {
            const auto id=u32(),width=u32(),height=u32(),lo=u32(),hi=u32();
            if(id>0x7fffffff || !width || !height || width>2048 || height>2048 ||
               (total+=std::size_t(width)*height)>64*1024*1024)throw std::runtime_error("invalid mask bounds");
            Mask mask{width,height,std::uint64_t(lo)|(std::uint64_t(hi)<<32),std::vector<unsigned char>(std::size_t(width)*height)};
            read(mask.eligible.data(),mask.eligible.size());
            if(std::any_of(mask.eligible.begin(),mask.eligible.end(),[](auto v){return v>1;}) ||
               !masks_.emplace(int(id),std::move(mask)).second)throw std::runtime_error("invalid or duplicate mask");
        }
        if(in.peek()!=EOF)throw std::runtime_error("trailing metadata");
    } catch(const std::runtime_error& e) {
        masks_.clear();
        std::cerr<<"[graphics] Gamma metadata: "<<e.what()<<"; keeping original texture colours. Reimport the mission cache to recover (docs/GAMMA.md).\n";
    }
}
std::vector<unsigned char> PaletteGamma::image(int id,int width,int height,const unsigned char* source) const {
    if(!adjustment_ || id<0 || masks_.empty())return {};
    const auto it=masks_.find(id);
    const auto size=std::size_t(width)*height*4;
    if(it==masks_.end() || it->second.width!=unsigned(width) || it->second.height!=unsigned(height) ||
       it->second.hash!=gamma_fingerprint(source,size)) {
        std::cerr<<"[graphics] Gamma metadata differs for texture "<<id<<"; keeping its original colours\n";
        return {};
    }
    std::vector<unsigned char> result(source,source+size);
    for(std::size_t pixel=0;pixel<it->second.eligible.size();++pixel)
        if(it->second.eligible[pixel])for(unsigned channel=0;channel<3;++channel)
            result[pixel*4+channel]=table_[source[pixel*4+channel]>>2];
    return result;
}
}
