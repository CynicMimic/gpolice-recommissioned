#pragma once
#include "player_view.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

namespace woj::mission {
// Row-major rotations on the CPU. Keep translations in double until they
// have been made relative to the camera: city coordinates span millions.
struct MotionRotation {
    std::array<double,9> m{1,0,0,0,1,0,0,0,1};
    Vec3 apply(Vec3 p) const {
        return {m[0]*p.x+m[1]*p.y+m[2]*p.z,m[3]*p.x+m[4]*p.y+m[5]*p.z,m[6]*p.x+m[7]*p.y+m[8]*p.z};
    }
    MotionRotation transpose() const {return {{m[0],m[3],m[6],m[1],m[4],m[7],m[2],m[5],m[8]}};}
    MotionRotation operator*(const MotionRotation& b) const {
        MotionRotation result;
        for(int i=0;i<3;++i)for(int j=0;j<3;++j)
            result.m[i*3+j]=m[i*3]*b.m[j]+m[i*3+1]*b.m[j+3]+m[i*3+2]*b.m[j+6];
        return result;
    }
    static MotionRotation eye(double yaw,double pitch,double roll) {
        const double cy=std::cos(yaw),sy=std::sin(yaw),cp=std::cos(pitch),sp=std::sin(pitch),cr=std::cos(roll),sr=std::sin(roll);
        return {{cy*cr+sy*sp*sr,-cp*sr,-sy*cr+cy*sp*sr,
                 cy*sr-sy*sp*cr,cp*cr,-sy*sr-cy*sp*cr,-sy*cp,-sp,-cy*cp}};
    }
    static MotionRotation basis(const steering::Matrix& b) {
        MotionRotation r;
        for(int i=0;i<3;++i)for(int j=0;j<3;++j)r.m[3*i+j]=b[3*j+i]/16384.;
        return r;
    }
    static MotionRotation body(double yaw,double pitch=0,double roll=0) {
        auto r=eye(yaw,pitch,roll);for(int i=6;i<9;++i)r.m[i]=-r.m[i];
        return r.transpose();
    }
    // The rotation `share` of the way from `from` to `to`, about one axis.
    static MotionRotation partial(const MotionRotation& from,const MotionRotation& to,double share) {
        const auto r=to*from.transpose();
        const auto& a=r.m;
        const double cosine=std::clamp((a[0]+a[4]+a[8]-1)/2,-1.,1.),angle=std::acos(cosine);
        const double sine=std::sin(angle);
        // No turn, or a half turn whose axis this cannot recover: keep `to`.
        if(sine<1e-9)return angle<1?from:to;
        Vec3 axis{(a[7]-a[5])/(2*sine),(a[2]-a[6])/(2*sine),(a[3]-a[1])/(2*sine)};
        const double t=share*angle,c=std::cos(t),s=std::sin(t),v=1-c;
        const MotionRotation turn{{c+axis.x*axis.x*v,axis.x*axis.y*v-axis.z*s,axis.x*axis.z*v+axis.y*s,
                                   axis.y*axis.x*v+axis.z*s,c+axis.y*axis.y*v,axis.y*axis.z*v-axis.x*s,
                                   axis.z*axis.x*v-axis.y*s,axis.z*axis.y*v+axis.x*s,c+axis.z*axis.z*v}};
        return turn*from;
    }
};
struct MotionPose {Vec3 position{};MotionRotation rotation{};};
struct FlightMotion {
    using Matrix=std::array<float,16>;
    SceneView past{},now{};
    MotionRotation past_eye{},now_eye{};
    std::unordered_map<const void*,MotionPose> objects;
    Matrix world{};
    static Vec3 difference(Vec3 a,Vec3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
    Matrix transform(const MotionPose& old,const MotionPose& current) const {
        const MotionRotation relative=old.rotation.m==current.rotation.m ? MotionRotation{} : old.rotation*current.rotation.transpose();
        const auto rotation=past_eye*relative*now_eye.transpose();
        const auto origin=relative.apply(difference(now.eye,current.position));
        const auto offset=difference(old.position,past.eye);
        const auto t=past_eye.apply({origin.x+offset.x,origin.y+offset.y,origin.z+offset.z});
        const auto& a=rotation.m;
        return {float(a[0]),float(a[3]),float(a[6]),0,float(a[1]),float(a[4]),float(a[7]),0,
                float(a[2]),float(a[5]),float(a[8]),0,float(t.x),float(t.y),float(t.z),1};
    }
};
}
