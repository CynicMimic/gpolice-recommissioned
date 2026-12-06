#pragma once
#include <algorithm>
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
    std::vector<unsigned char> image_;
    std::map<int,int> hierarchies_,trees_;
    int stage_=0;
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
        const int address=at+0x54,offset=address-stage_;
        // The subsequent CD cache overwrites this upper part of MAING's
        // staging image with resource bytes. Those words are not inferred.
        if(address>=-cache_bytes-overhead || offset<0 || offset+4>int(image_.size()))return 0;
        const auto* p=image_.data()+offset;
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
        // 80026620, original150-object collision-pair and pointer tables.
        allocate(150*149*4);allocate(150*4);allocate(150*4);
    }
    void seal_heap(){heap_known_=false;}
    void invalidate(){enabled_=heap_known_=false;}
    void timer(){small(20);small(40);}
    void asteroid(){small(132);small(148);small(144);small(208);draw();small(272);}
    int actor(int kind,int model,int hrc,int srt,unsigned flags,int placed_flags,bool player) {
        if(!enabled_)return 0;
        if(kind==12){small(152);small(148);return 0;}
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
        small(208);if((flags&12)!=4)small(140);
        const int depth=draw();
        // Unparked craft construct additional body attachments. Existing
        // drawable slots remain untouched, but no later slab is predicted.
        if(!(placed_flags&1))seal_heap();
        small(28);return depth;
    }
};
}
