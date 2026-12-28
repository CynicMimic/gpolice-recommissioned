#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <vector>

namespace woj::mission {
// PAL GP3DSP leaves drawable+54 untouched. MAING subsequently reads that word
// to space callbacks before the first visible draw. Reproduce known, unused slots
// from source loader bytes; never read uninitialized native storage.
class DrawableResidue {
    struct Pool { int first=0,stride=0,used=0,count=0; };
    std::map<int,Pool> pools_;
    std::vector<std::pair<int,int>> free_;
    std::vector<unsigned char> image_,cache_;
    std::map<int,int> hierarchies_,trees_;
    int stage_=0,capacity_=150;
    bool enabled_=false,heap_known_=false;
    static constexpr int cache_bytes=100*1024,overhead=44;
    static int payload(int bytes) {return (bytes+7)&~7;}
    static int slab_bytes(int size) {
        const int stride=size+4,count=std::max(1,2024/stride);
        int tail=stride<2024?2024%stride:0;
        if(tail>256)tail=0;
        return count*stride+tail+24;
    }
    int allocate(int bytes) {
        if(!heap_known_)return 0;
        for(auto i=free_.rbegin();i!=free_.rend();++i)if(i->second-i->first>=bytes+overhead) {
            i->second-=bytes+overhead;return i->second;
        }
        invalidate();return 0;
    }
    int small(int bytes) {
        if(!enabled_)return 0;
        const int size=payload(bytes);
        auto& p=pools_[size];
        if(p.used==p.count) {
            const int slab=allocate(slab_bytes(size));
            if(!slab)return 0;
            p={slab+28,size+4,0,std::max(1,2024/(size+4))};
        }
        return p.first+p.stride*p.used++;
    }
    int draw() {
        const int at=small(100);
        if(!at)return 0;
        const int address=at+0x54;
        const bool cached=address>=-cache_bytes-overhead;
        const int offset=cached?address+cache_bytes+overhead:address-stage_;
        const auto& bytes=cached?cache_:image_;
        if(offset<0 || offset+4>int(bytes.size()))return 0;
        const auto* p=bytes.data()+offset;
        return std::int32_t(std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|
                            (std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24));
    }
    int nodes(const std::map<int,int>& counts,int id) {
        if(!id)return 1;
        auto found=counts.find(id);
        if(found==counts.end()){invalidate();return 0;}
        return found->second;
    }
public:
    void load(const std::filesystem::path& path) {
        std::ifstream f(path,std::ios::binary);
        image_={std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};
        cache_.clear();capacity_=150;
        if(image_.empty())return;
        std::ifstream cache(path.parent_path()/"orbital-cache.bin",std::ios::binary|std::ios::ate);
        std::array<unsigned char,8> header{};
        if(cache.tellg()!=cache_bytes+8 ||
           !cache.seekg(0).read(reinterpret_cast<char*>(header.data()),header.size()) ||
           header[0]!='O' || header[1]!='R' || header[2]!='C' || header[3]!='1' ||
           (header[4]!=150 && header[4]!=250) || header[5] || header[6] || header[7])return;
        cache_.resize(cache_bytes);
        if(!cache.read(reinterpret_cast<char*>(cache_.data()),cache_bytes)){cache_.clear();return;}
        capacity_=header[4];
    }
    void hierarchy(int id,int count){hierarchies_[id]=count;}
    void tree(int id,int count){trees_[id]=count;}
    void reset(int profiles) {
        pools_.clear();free_.clear();enabled_=heap_known_=!image_.empty()&&profiles>0;
        if(!enabled_)return;
        stage_=-((int(image_.size())+2047)&~2047)-overhead;
        // 8001b3bc: temporary268-entry profile map, then148 bytes per unique
        // authored craft type. Only the compact profile slab survives loading.
        const int size=payload(148*profiles),slab=slab_bytes(size);
        const int at=-(cache_bytes+overhead+slab_bytes(0x430)+overhead+slab+overhead);
        free_={{-0x200000,at},{at+slab+overhead,0}};
        pools_[size]={at+28,size+4,1,std::max(1,2024/(size+4))};
        // Two periodic callbacks(8002c424) and the null component(800244d8)
        // already own three24-byte records. Their slab predates staging.
        pools_[24]={28,28,3,72};
        // 80026620 allocates the pair table followed by two pointer arrays.
        allocate(capacity_*(capacity_-1)*4);allocate(capacity_*4);allocate(capacity_*4);
    }
    void seal_heap(){heap_known_=false;}
    void invalidate(){enabled_=heap_known_=false;}
    void timer(){small(20);small(40);}
    void message(){small(8);}
    void asteroid(){small(132);small(148);small(144);small(208);draw();small(272);}
    int actor(int kind,int model,int hrc,int srt,int placed_flags,bool player,
              const std::array<unsigned,4>& effects,bool asteroid) {
        if(!enabled_)return 0;
        if(kind==12){small(152);small(148);return 0;}
        if(kind==5) {
            // 800ad5c0, then the placed gun's hierarchy and collision body.
            small(212);
            for(int i=nodes(hierarchies_,hrc);i>0;--i)small(148);
            for(int i=nodes(trees_,srt);i>0;--i)small(144);
            small(208);draw();small(28);return 0;
        }
        if((player&&model!=953)||(!player&&kind!=1&&kind!=3)){invalidate();return 0;}
        const int h=nodes(hierarchies_,hrc),s=nodes(trees_,srt);
        if(placed_flags&~1){invalidate();return 0;}
        small(player?564:500);
        for(int i=0;i<h;++i)small(148);
        for(int i=0;i<s;++i)small(144);
        if(player) {
            const int depth=draw();small(208);small(140);small(28);return depth;
        }
        // 8007070c tests placement byte+10's parked bit, not profile flags.
        if(placed_flags&1)small(20);
        small(208);small(140);
        const int depth=draw();
        // 8007133c / 8006d098 walk four profile effects up to the first
        // empty slot. 8005dafc allocates a component for each enabled one.
        for(unsigned effect:effects) {
            const unsigned type=effect&31;
            if(!type)break;
            if(type&(placed_flags&1?10u:15u))small(272);
        }
        small(28);
        if(asteroid)small(272);
        return depth;
    }
};
}
