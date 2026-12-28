#pragma once

#include "city_visibility.hpp"
#include "flight_geometry.hpp"

namespace woj::mission {

// A corner panel can cover just part of the reverse wall, even across
// its diagonal. Require exactly the same plane and positive common area.
// If coplanar triangles have disjoint interiors, at least one of their
// six edge lines separates them. Edge and corner contact do not count.
inline bool opposite_overlap(const WorldVertex* a,const WorldVertex* b) {
    using namespace flight_math;
    auto point=[](const WorldVertex& v){return Vec3{v.x,v.y,v.z};};
    auto normal=[&](const WorldVertex* v) {
        return cross(sub(point(v[1]),point(v[0])),sub(point(v[2]),point(v[0])));
    };
    const auto na=normal(a);
    for(int k=0;k<3;++k)if(dot(na,sub(point(b[k]),point(a[0])))!=0)return false;
    const auto nb=normal(b);
    if(dot(na,nb)>=0)return false; // same winding or degenerate
    auto separated=[&](const WorldVertex* p,const WorldVertex* q,Vec3 n) {
        for(int k=0;k<3;++k) {
            const auto start=point(p[k]),edge=sub(point(p[(k+1)%3]),start);
            auto inside=[&](int i){return dot(n,cross(edge,sub(point(q[i]),start)))>0;};
            if(!inside(0) && !inside(1) && !inside(2))return true;
        }
        return false;
    };
    return !separated(a,b,na) && !separated(b,a,nb);
}

// One light group is one placement's vertices for a single material. Some
// thin parts have two coincident polygons with opposite winding and separate
// lighting. Identify them once, without changing the imported vertex order.
inline std::vector<CityVertexRange> city_face_pairs(const WorldMesh& mesh,
                                                    std::vector<CityVertexRange>* partial=nullptr) {
    std::vector<CityVertexRange> ranges;
    if(partial)partial->clear();
    const auto& v=mesh.vertices;
    if(mesh.face_flags.size()*3!=v.size())return ranges;
    auto same=[&](unsigned i,unsigned j) {
        return v[i].x==v[j].x && v[i].y==v[j].y && v[i].z==v[j].z;
    };
    // Partial faces must be replayable together in one material batch.
    // Moving models are tested across batches for exact pairs only.
    const bool check_partial=partial && !mesh.light_groups.empty();
    auto collect=[&](const WorldMesh::LightGroup& group) {
        // SHP has a byte face count, each polygon at most two triangles.
        // Skip non-SHP spans instead of doing an unbounded pair search.
        constexpr unsigned limit=255*2;
        if(group.count<6 || group.count>3*limit || group.first%3 || group.count%3 ||
           group.first>v.size() || group.count>v.size()-group.first)return;
        const unsigned end=group.first+group.count;
        std::array<bool,limit> paired{},overlap{};
        auto opaque=[&](unsigned i) {return !(mesh.face_flags[i/3]&0x100);};
        // A B C, A C D in world_assets.py. Reversing a quad can change
        // its diagonal, so comparing only individual triangles misses it.
        auto quad=[&](unsigned i) {
            return i+6<=end && opaque(i+3) && same(i,i+3) && same(i+2,i+4);
        };
        for(unsigned i=group.first;i<end;i+=3) {
            if(!opaque(i))continue;
            for(unsigned j=i+3;j<end;j+=3) {
                if(!opaque(j))continue;
                const bool triangle=(same(i,j+2) && same(i+1,j+1) && same(i+2,j)) ||
                                    (same(i,j) && same(i+1,j+2) && same(i+2,j+1)) ||
                                    (same(i,j+1) && same(i+1,j) && same(i+2,j+2));
                const bool reversed=j>=i+6 && quad(i) && quad(j) &&
                    ((same(i,j+5) && same(i+1,j+2) && same(i+2,j+1) && same(i+5,j)) ||
                     (same(i,j+1) && same(i+1,j) && same(i+2,j+5) && same(i+5,j+2)));
                const unsigned a=(i-group.first)/3,b=(j-group.first)/3;
                if(!triangle && !reversed) {
                    if(check_partial && opposite_overlap(&v[i],&v[j]))
                        overlap[a]=overlap[b]=true;
                    continue;
                }
                paired[a]=paired[b]=true;
                if(reversed)paired[a+1]=paired[b+1]=true;
            }
        }
        for(unsigned t=0;t<group.count/3;++t)if(paired[t] || overlap[t]) {
            auto& out=paired[t]?ranges:*partial;
            const unsigned first=group.first+3*t;
            if(!out.empty() && out.back().end==first)out.back().end+=3;
            else out.push_back({first,first+3});
        }
    };
    // A moving SHP is one local coordinate system, without the city's
    // placement groups. Its two sides can have different materials.
    if(mesh.light_groups.empty() && !mesh.baked_light && !(mesh.shape_flags&0x20))
        collect({{},0,unsigned(v.size())});
    else for(const auto& group:mesh.light_groups)collect(group);
    return ranges;
}

} // namespace woj::mission
