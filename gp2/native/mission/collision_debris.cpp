#include "collision.hpp"
#include "steering.hpp"
#include <algorithm>
#include <cstdlib>

namespace woj::mission {
namespace {
using Matrix=std::array<std::int16_t,9>;
int product(int a,int b) {return (a*b+((a^b)<0?-8192:8192))>>14;}
Matrix rotation(const SteeringTables& t,int yaw,int pitch,int roll) {
    const int sy=t.sine(yaw),cy=t.cosine(yaw);
    int up_x=0,up_y=16384,up_z=0,fx=sy,fy=0,fz=cy;
    if(std::uint16_t(pitch)) {
        const int sp=t.sine(pitch),cp=t.cosine(pitch);
        up_x=product(sy,sp);up_y=cp;up_z=product(cy,sp);
        fx=product(sy,cp);fy=-sp;fz=product(cy,cp);
    }
    int x=cy,y=0,z=-sy;
    if(std::uint16_t(roll)) {
        const int sr=t.sine(roll),cr=t.cosine(roll);
        x=(cy*cr+up_x*sr)>>14;
        y=product(up_y,sr);
        z=(-sy*cr+up_z*sr)>>14;
        up_x=(up_x*cr-cy*sr)>>14;up_y=product(up_y,cr);up_z=(up_z*cr+sy*sr)>>14;
    }
    return {std::int16_t(x),std::int16_t(y),std::int16_t(z),std::int16_t(up_x),
            std::int16_t(up_y),std::int16_t(up_z),std::int16_t(fx),std::int16_t(fy),std::int16_t(fz)};
}
constexpr unsigned tints[8][3]={{143,144,121},{110,111,90},{127,127,106},{148,133,97},
                                {117,108,67},{98,90,67},{80,81,60},{87,78,37}};
}

bool CollisionData::in_orbital_sector(int region,CollisionVector pos) const {
    if(region<0 || std::size_t(region)>=orbital_sectors.size())return false;
    const auto& s=orbital_sectors[region];
    unsigned distance=0;
    for(int k=0;k<3;++k) {
        const int delta=std::int32_t(unsigned(pos[k])-unsigned(s[k]))>>12;
        distance+=unsigned(delta)*unsigned(delta);
    }
    const int radius=s[3]>>12;
    return std::int32_t(distance)<=radius*radius;
}
int CollisionData::orbital_region(CollisionVector pos) const {
    int found=INT32_MAX;
    for(unsigned i=0;i<orbital_sectors.size();++i)
        if(in_orbital_sector(int(i),pos))found=int(i);
    return found;
}
void CollisionData::prime_debris(CollisionVector camera) {
    debris_camera=camera;
    debris.clear();
    if(debris_templates.empty())return;
    for(int i=0;i<64;++i) {
        DebrisSlot slot;
        slot.position={(i>>4)<<20,((i>>2)&3)<<20,(i&3)<<20};
        slot.shape=debris_templates[i%3].shape;
        const auto& rgb=tints[i%8];
        slot.tint=std::uint16_t(32768+(rgb[0]>>3)*1024+(rgb[1]>>3)*32+(rgb[2]>>3));
        debris.push_back(slot);
        debris_volumes[i].removed=true;
    }
}

void CollisionData::step_debris(const SteeringTables& tables,CollisionVector camera,int draw_count,unsigned& seed) {
    if(debris.empty())return;
    CollisionVector cell{},slice{},block{};
    bool jump=false;
    for(int axis=0;axis<3;++axis) {
        const int adjusted=std::int32_t(unsigned(camera[axis])+0x80000);
        cell[axis]=(unsigned(adjusted)>>20)&3;
        block[axis]=adjusted&int(0xffc00000u);
        const int old_cell=((unsigned(debris_camera[axis])+0x80000)>>20)&3;
        int change=cell[axis]-old_cell;
        if(change>1)change=-1;
        else if(change < -1)change=1;
        slice[axis]=change>0 ? (cell[axis]+1)%4 : change<0 ? (cell[axis]+2)%4 : -1;
        if (std::abs(std::int64_t(camera[axis])-debris_camera[axis])>0x200000)jump=true;
    }
    if(jump) {debris_camera=camera;slice.fill(-1);}
    else for(int axis=0;axis<3;++axis)
        if(slice[axis]>=0)debris_camera[axis]=std::int32_t((unsigned(camera[axis])+0x80000)&0xfff00000u);
    for(int i=0;i<64;++i) {
        auto& slot=debris[i];
        const CollisionVector index{i>>4,(i>>2)&3,i&3};
        bool changed=false;
        if(index[0]==slice[0] || index[1]==slice[1] || index[2]==slice[2]) {
            for(int k=0;k<3;++k) {
                const int offset=cell[k]-index[k];
                unsigned base=block[k];
                if(offset>2)base+=0x400000;
                if(offset < -1)base-=0x400000;
                slot.position[k]=std::int32_t(base|(unsigned(index[k])<<20)|
                                      ((steering::next_random(seed)*31)&0xfffff));
            }
            const int yaw=steering::next_random(seed)*2;
            slot.pitch=std::uint16_t(steering::next_random(seed)*2);
            slot.roll=std::uint16_t(steering::next_random(seed)*2);
            slot.matrix=rotation(tables,yaw,slot.pitch,slot.roll);
            const int spin=steering::next_random(seed)%3;
            slot.flags=0;
            if(spin) {
                const int a=steering::next_random(seed)%(spin==1?30:127);
                const int b=steering::next_random(seed)%(spin==1?127:30);
                slot.flags=std::uint16_t(a*4+b*512);
            }
            if(orbital_region(slot.position)==INT32_MAX)++slot.flags;
            changed=true;
        }
        slot.visible=i<draw_count && (slot.flags&1);
        if(slot.visible) {
            slot.pitch+=std::uint16_t((slot.flags&0x1fc)>>2);
            slot.roll+=std::uint16_t(slot.flags>>9);
            slot.matrix=rotation(tables,0,slot.pitch,slot.roll);
            changed=true;
        }
        if(!changed)continue;
        auto& volume=debris_volumes[i];
        volume.center=slot.position;
        volume.removed=!slot.flags;
        const auto& normals=debris_templates[i%3].planes;
        for(int j=0;j<volume.plane_count;++j) {
            const auto& p=normals[j];
            auto& rotated=planes[volume.first_plane+j];
            for(int k=0;k<3;++k)
                rotated.normal[k]=(p.normal[0]*slot.matrix[k]+p.normal[1]*slot.matrix[k+3]+
                                   p.normal[2]*slot.matrix[k+6])>>14;
        }
    }
}
}
