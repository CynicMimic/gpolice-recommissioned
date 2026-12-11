// Vertical first-hit clipping adapted from GP1's native_shadow_surfaces.c.
// All clipping is in receiver-local world coordinates, before camera projection.
#pragma once
#include "flight.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace woj::mission::projected_shadow {
using Triangle = std::array<Vec3,3>;
using Polygon = std::vector<Vec3>;
struct Plane {
    double x,y,z,d;
    double at(Vec3 p) const {return x*p.x+y*p.y+z*p.z+d;}
};
// Into out, which may hold an earlier polygon's storage (no allocation once
// it is large enough). The same arithmetic as the returning form below.
inline void clip(const Polygon& in,const Plane& plane,Polygon& out,double sign=1) {
    out.clear();
    if(in.empty())return;
    auto a=in.back();double da=sign*plane.at(a);
    for(auto b:in) {
        const double db=sign*plane.at(b);
        if((da>=0)!=(db>=0)) {
            const double t=da/(da-db);
            out.push_back({a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),a.z+t*(b.z-a.z)});
        }
        if(db>=0)out.push_back(b);
        a=b;da=db;
    }
}
inline Polygon clip(const Polygon& in,const Plane& plane,double sign=1) {
    Polygon out;clip(in,plane,out,sign);return out;
}
inline bool has_area(const Polygon& p) {
    for(std::size_t i=1;i+1<p.size();++i)
        if(std::abs((p[i].x-p[0].x)*(p[i+1].z-p[0].z)-(p[i].z-p[0].z)*(p[i+1].x-p[0].x))>1e-6)return true;
    return false;
}
struct Surface {
    Triangle vertices;
    // y = ax + bz + c. select() has already rejected vertical triangles.
    std::array<double,3> height;
    std::array<Plane,5> blocker;
    double x0,x1,y0,y1,z0,z1;
    Surface(Triangle v,double ceiling):vertices(v) {
        const auto p=v[0],q=v[1],r=v[2];
        const double dx=q.x-p.x,dz=q.z-p.z,ex=r.x-p.x,ez=r.z-p.z;
        const double area=dx*ez-dz*ex;
        const double a=((q.y-p.y)*ez-(r.y-p.y)*dz)/area;
        const double b=(dx*(r.y-p.y)-ex*(q.y-p.y))/area;
        const double c=p.y-a*p.x-b*p.z;
        height={a,b,c};
        const double sign=area>0?1:-1;
        for(unsigned i=0;i<3;++i) {
            const auto u=v[i],s=v[(i+1)%3];
            const double nx=(u.z-s.z)*sign,nz=(s.x-u.x)*sign;
            blocker[i]={nx,0,nz,-nx*u.x-nz*u.z};
        }
        blocker[3]={a,-1,b,c-1}; // Ignore coplanar reconstruction noise, as in GP1.
        blocker[4]={-a,0,-b,ceiling-c};
        x0=std::min({p.x,q.x,r.x});x1=std::max({p.x,q.x,r.x});
        y0=std::min({p.y,q.y,r.y});y1=std::max({p.y,q.y,r.y});
        z0=std::min({p.z,q.z,r.z});z1=std::max({p.z,q.z,r.z});
    }
};
inline void subtract(const Polygon& src,const std::array<Plane,5>& planes,std::vector<Polygon>& out) {
    Polygon overlap=src;
    for(const auto& p:planes){overlap=clip(overlap,p);if(!has_area(overlap)){out.push_back(src);return;}}
    Polygon inside=src;
    for(const auto& p:planes) {
        auto outside=clip(inside,p,-1);
        if(has_area(outside))out.push_back(std::move(outside));
        inside=clip(inside,p);
    }
}
// Cockpit receivers (docs/SHADOWS.md#cockpit-shadows). A cockpit face can
// stand vertically in the world, so its pieces are kept by their true area,
// not their area seen from above, and a vertical face inside a column is
// darkened like any other.
inline bool has_area3(const Polygon& p) {
    for(std::size_t i=1;i+1<p.size();++i) {
        const double ax=p[i].x-p[0].x,ay=p[i].y-p[0].y,az=p[i].z-p[0].z;
        const double bx=p[i+1].x-p[0].x,by=p[i+1].y-p[0].y,bz=p[i+1].z-p[0].z;
        const double cx=ay*bz-az*by,cy=az*bx-ax*bz,cz=ax*by-ay*bx;
        if(cx*cx+cy*cy+cz*cz>1e-12)return true;
    }
    return false;
}
// subtract() with the true-area test.
inline void subtract3(const Polygon& src,const std::array<Plane,5>& planes,std::vector<Polygon>& out) {
    Polygon overlap=src;
    for(const auto& p:planes){overlap=clip(overlap,p);if(!has_area3(overlap)){out.push_back(src);return;}}
    Polygon inside=src;
    for(const auto& p:planes) {
        auto outside=clip(inside,p,-1);
        if(has_area3(outside))out.push_back(std::move(outside));
        inside=clip(inside,p);
    }
}
// The vertical column under one caster triangle: the three side planes of
// its outline seen from above, facing inward. False for a triangle with no
// area from above, which casts nothing.
struct Column {
    std::array<Plane,3> sides;double x0,x1,z0,z1;
    bool build(const Triangle& v) {
        const double area=(v[1].z-v[0].z)*(v[2].x-v[0].x)-(v[1].x-v[0].x)*(v[2].z-v[0].z);
        if(std::abs(area)<.0001)return false;
        const double sign=area>0?-1:1;
        for(unsigned i=0;i<3;++i) {
            const auto u=v[i],s=v[(i+1)%3];
            const double nx=(u.z-s.z)*sign,nz=(s.x-u.x)*sign;
            sides[i]={nx,0,nz,-nx*u.x-nz*u.z};
        }
        x0=std::min({v[0].x,v[1].x,v[2].x});x1=std::max({v[0].x,v[1].x,v[2].x});
        z0=std::min({v[0].z,v[1].z,v[2].z});z1=std::max({v[0].z,v[1].z,v[2].z});
        return true;
    }
};
inline std::vector<Polygon> first_hit(const Surface& r,const std::vector<Surface>& surfaces,double ceiling) {
    Polygon face(r.vertices.begin(),r.vertices.end());
    if(r.y1>ceiling)face=clip(face,{0,-1,0,ceiling});
    std::vector<Polygon> fragments;
    if(has_area(face))fragments.push_back(std::move(face));
    for(const auto& b:surfaces) {
        if(fragments.empty())break;
        if(&r==&b || b.y1<=r.y0+1 || b.x1<=r.x0 || b.x0>=r.x1 ||
           b.z1<=r.z0 || b.z0>=r.z1 || r.height==b.height)continue;
        std::vector<Polygon> next;
        for(const auto& f:fragments)subtract(f,b.blocker,next);
        fragments.swap(next);
    }
    return fragments;
}
}
