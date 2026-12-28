#pragma once

#include "view_depth.hpp"
#include "world.hpp"
#include <map>
#include <cmath>

namespace woj::mission {

// The two PAL regions each contain the same two-cell stretch of tunnel.
// Pick the end in sight, once for the entire world pass. Collision can still
// belong to either region. See docs/GATE-TRANSITIONS.md.
struct GateView {
    std::size_t region;
    ViewRange depth;
    double air=1;
    // The selected region's door, pointing towards the other copy.
    const CollisionGate* door=nullptr;
    double lighting=0;
};

inline GateView gate_view(const std::vector<WorldRegion>& regions,const std::vector<CollisionGate>& gates,
                          std::size_t current,const ViewRange& range,const std::vector<ViewRange>& domes,
                          Vec3 eye,double yaw,double pitch) {
    const auto depth=[&](std::size_t i){return domes.empty()?range:domes.at(i);};
    const GateView normal{current,depth(current)};
    if(!normal.depth.radial)return normal;

    constexpr double cell=131072,span=2*cell,approach=49152;
    const auto ease=[](double t) {
        t=std::clamp(t,0.,1.);
        return t*t*(3-2*t);
    };
    for(const auto& g:gates) {
        if(!g.open || g.source!=int(current) || g.destination==g.source ||
           std::size_t(g.destination)>=regions.size() || g.width!=1 || (g.yaw&16383))continue;
        const bool x=g.yaw&16384;
        const int along=x?0:2,across=2-along;
        const double sign=g.yaw&32768?-1:1;
        const auto axis=[&](Vec3 v){return x?v.x:v.z;};
        const auto& here=regions[current].play_bounds;
        const double start=axis(sign>0?here.max:here.min);
        const double d=sign*(axis(eye)-start);
        if(d < -approach || d > span+approach)continue;
        const double lateral=std::abs((x?eye.z:eye.x)-g.position[across]);
        const double height=std::abs(eye.y-g.position[1]-10240);
        if(lateral>=32768 || height>=30480)continue;

        // Use the real opposite door. A link record can name a different
        // tangent, and a door can be inset by more than the usual 32768.
        const auto& there=regions[g.destination].play_bounds;
        const double end=axis(sign>0?there.min:there.max);
        const auto inset=[](double value){return value==32768 || value==49152;};
        if(sign*(end-start)!=span || !inset(sign*(start-g.position[along])))continue;
        const auto reverse=std::find_if(gates.begin(),gates.end(),[&](const CollisionGate& back) {
            return back.open && back.source==g.destination && back.destination==g.source &&
                   back.yaw==(g.yaw^32768) && back.width==g.width &&
                   back.position[across]==g.position[across] && back.position[1]==g.position[1] &&
                   inset(sign*(back.position[along]-end));
        });
        if(reverse==gates.end())continue;

        // Near a mouth, keep the nearer exterior in an oblique view. At the
        // middle, change ends while facing the side wall. Both choices meet
        // at the same neutral range and colour. No state survives a turn.
        const double facing=sign*(x?std::sin(yaw):std::cos(yaw))*std::cos(pitch);
        const double bias=.75*std::clamp((d-cell)/cell,-1.,1.);
        const double sight=facing+bias;
        const bool forward=sight>0 || (sight==0 && g.destination<g.source);
        const bool ahead=d>=span || (d>0 && forward);
        const std::size_t region=ahead?std::size_t(g.destination):current;
        const double from_far=ahead?d:span-d;
        const double from_near=span-from_far;
        const double alignment=ease((ahead?sight:-sight)/.4);
        // Outside, taper the change at the edges of the aperture, including
        // a pilot passing across the entrance without ever flying through.
        const double edge=std::min(32768-lateral,30480-height);
        const double outside=std::max(0.,-std::min(d,span-d));
        const double coverage=outside>0?ease(edge/(outside*.5)):1;
        const double approach_weight=ease(1+from_near/approach)*coverage;
        const double air=1-approach_weight*(1-alignment*ease(from_far/81920));
        const double reach=1-approach_weight*(1-alignment*ease(from_far/(1.5*cell)));
        auto r=depth(region);
        // Enter with the smallest PAL dome's long sightline. Its black
        // distance lies inside the common mesh even in a large city.
        static const auto tunnel=furthest_range(3*cell,3*cell);
        const auto limit=[&](int v,int cap){return int(std::round(v+(1-reach)*(std::min(v,cap)-v)));};
        r.fade=limit(r.fade,tunnel.fade);
        r.black=limit(r.black,tunnel.black);
        r.far_plane=limit(r.far_plane,tunnel.far_plane);
        if(r.furthest)r.footprint+=(1-reach)*(tunnel.footprint-r.footprint);
        return {region,r,air,ahead?&*reverse:&g,coverage*ease(1-outside/approach)};
    }
    return normal;
}

// Some matching tunnel pieces have different lamp colours and positions
// on the two regions' lamp lists. Match the actual lit spans, never just
// their placement coordinates. Keep the material order of both cities.
struct GateLighting {
    struct Span {unsigned first,other,count;float mix;};
    std::vector<Span> spans;
    // Keep just the opposite light groups, in local order. This mesh
    // never goes to GL and needs no whole-city colour or vertex buffer.
    WorldMesh lights;

    GateLighting(const std::vector<WorldRegion>& regions,const CollisionGate& door) {
        const auto& a=regions[door.source];
        const auto& b=regions[door.destination].geometry;
        const auto& mesh=a.geometry;
        if(mesh.normals.size()!=mesh.vertices.size() || b.normals.size()!=b.vertices.size() ||
           !mesh.baked_light || !b.baked_light ||
           !(mesh.has_city_lamps || mesh.has_map_lamps || b.has_city_lamps || b.has_map_lamps))return;
        const int axis=(door.yaw&16384)?0:2,sign=(door.yaw&32768)?-1:1;
        const auto& face=sign>0?a.play_bounds.max:a.play_bounds.min;
        const double wall=axis==0?face.x:face.z;
        auto fraction=[&](const WorldMesh::LightGroup& g) {
            return sign*(g.origin[axis]-wall)/262144.;
        };
        auto inside=[&](const WorldMesh::LightGroup& g) {
            return fraction(g)>=0 && fraction(g)<=1 &&
                std::abs(double(g.origin[2-axis])-door.position[2-axis])<=65536 &&
                std::abs(double(g.origin[1])-door.position[1])<=65536;
        };
        lights.baked_light=true;
        lights.map_lamps=b.map_lamps;
        lights.has_city_lamps=b.has_city_lamps;
        lights.has_map_lamps=b.has_map_lamps;
        std::multimap<steering::Vector,const WorldMesh::LightGroup*> candidates;
        for(const auto& g:b.light_groups)if(inside(g))candidates.emplace(g.origin,&g);
        for(const auto& g:mesh.light_groups)if(inside(g)) {
            auto [it,end]=candidates.equal_range(g.origin);
            for(;it!=end;++it) {
                const auto& h=*it->second;
                if(g.count!=h.count || !std::equal(mesh.normals.begin()+g.first,mesh.normals.begin()+g.first+g.count,
                                                     b.normals.begin()+h.first))continue;
                if(!std::equal(mesh.vertices.begin()+g.first,mesh.vertices.begin()+g.first+g.count,
                               b.vertices.begin()+h.first,[](const WorldVertex& v,const WorldVertex& w) {
                    return v.x==w.x && v.y==w.y && v.z==w.z && v.u==w.u && v.v==w.v &&
                           v.r==w.r && v.g==w.g && v.b==w.b;
                }))continue;
                const double t=fraction(g);
                auto group=h;
                group.first=unsigned(lights.vertices.size());
                group.lamp_first=unsigned(lights.lamp_indices.size());
                lights.light_groups.push_back(group);
                const auto copy=[](auto& dst,const auto& src,unsigned first,unsigned count) {
                    dst.insert(dst.end(),src.begin()+first,src.begin()+first+count);
                };
                copy(lights.vertices,b.vertices,h.first,h.count);
                copy(lights.normals,b.normals,h.first,h.count);
                copy(lights.lamp_indices,b.lamp_indices,h.lamp_first,h.lamp_count);
                spans.push_back({g.first,group.first,g.count,float(t*t*(3-2*t))});
                candidates.erase(it);
                break;
            }
        }
    }
};

} // namespace woj::mission
