// [Graphics] FrameRate blending helpers (docs/FRAME-RATE.md). No display or disc needed.
// Build: cmake --build build --target woj-frame-interpolation-check
#include "frame_interpolation.hpp"
#include "steering.hpp"
#include "player_view.hpp"
#include <cmath>
#include <iostream>
#include <string>

using namespace woj::mission;
namespace {
int checks=0,failures=0;
void expect(bool ok,const std::string& what) {
    ++checks;
    if(!ok){++failures;std::cout<<"FAIL "<<what<<'\n';}
}
constexpr double pi=3.14159265358979323846;
// Q14 yaw rotation, rows right/up/nose as the original bases.
steering::Matrix yaw_matrix(double a) {
    const int c=int(std::lround(std::cos(a)*16384)),s=int(std::lround(std::sin(a)*16384));
    return {std::int16_t(c),0,std::int16_t(-s),0,16384,0,std::int16_t(s),0,std::int16_t(c)};
}
double yaw_of(const steering::Matrix& m) {return std::atan2(m[6],m[8]);}
int largest_difference(const steering::Matrix& a,const steering::Matrix& b) {
    int d=0;for(int i=0;i<9;++i)d=std::max(d,std::abs(a[i]-b[i]));
    return d;
}
}

int main() {
    // A spectator override must not replace the ordinary selected camera.
    {
        Flight f{};
        f.position={1000,2000,3000};f.flyby_eye={-4000,5000,-6000};
        f.camera_height=2700;f.camera_tilt=1700;
        f.camera_distance=18000;f.camera_eased_distance=16000;
        auto same=[](const SceneView& a,const SceneView& b) {
            return a.eye.x==b.eye.x && a.eye.y==b.eye.y && a.eye.z==b.eye.z &&
                   a.yaw==b.yaw && a.pitch==b.pitch && a.roll==b.roll;
        };
        for(auto vehicle:{PlayerVehicle::havoc,PlayerVehicle::venom,PlayerVehicle::raptor,PlayerVehicle::rhino,PlayerVehicle::corsair}) {
            f.inventory.vehicle=vehicle;
            for(int mode:{0,1,5}) {
                f.view_mode=mode;
                expect(same(player_camera(f,true),player_camera(f,true,0,0,mode)),
                       "selected camera equals explicit spectator view for craft "+std::to_string(int(vehicle))+" mode "+std::to_string(mode));
            }
        }
        const auto flyby=player_camera(f,true);
        expect(flyby.eye.x==f.flyby_eye.x && flyby.eye.y==f.flyby_eye.y && flyby.eye.z==f.flyby_eye.z,
               "ordinary flyby camera uses its fixed eye");
        f.view_mode=1;
        expect(same(player_camera(f,true,0,0,5),flyby) && f.view_mode==1,
               "spectator flyby override leaves the selected live camera unchanged");
    }
    // Bases.
    {
        const auto a=yaw_matrix(0.1),b=yaw_matrix(0.5);
        const auto start=blend_basis(a,b,0),end=blend_basis(a,b,1),mid=blend_basis(a,b,0.5);
        expect(start && largest_difference(*start,a)<=2,"basis t=0 is the previous field");
        expect(end && largest_difference(*end,b)<=2,"basis t=1 is the current field");
        expect(mid && std::abs(yaw_of(*mid)-0.3)<1e-3,"basis midpoint turns half way");
        const auto across=blend_basis(yaw_matrix(pi-0.05),yaw_matrix(-pi+0.05),0.5);
        expect(across && std::abs(std::abs(yaw_of(*across))-pi)<1e-3,"basis takes the short way across 180 degrees");
        expect(!blend_basis(yaw_matrix(0),yaw_matrix(2.0),0.5),"a turn over 90 degrees in one field is not blended");
        expect(bool(blend_basis(yaw_matrix(0),yaw_matrix(2.0),0.5,pi)),"the turn limit is a parameter");
        steering::Matrix scaled=a;for(auto& v:scaled)v=std::int16_t(v/2);
        expect(!blend_basis(scaled,b,0.5),"a scaled basis is not blended");
        steering::Matrix mirror_a=a,mirror_b=b;
        for(int i=0;i<3;++i){mirror_a[i]=std::int16_t(-mirror_a[i]);mirror_b[i]=std::int16_t(-mirror_b[i]);}
        const auto mirrored=blend_basis(mirror_a,mirror_b,0.5);
        expect(mirrored && mirrored->at(0)<0 && std::abs(std::atan2(mirrored->at(6),mirrored->at(8))-0.3)<1e-3,
               "a reflected basis blends and stays reflected");
        expect(!blend_basis(mirror_a,b,0.5),"a reflection against a rotation is not blended");
        expect(blend_basis(a,a,0.37)==a,"an unchanged basis is returned exactly");
    }
    // Camera angles, blended as one rotation.
    {
        double y=0.4,p=0.2,r=-0.1;
        blend_angles(0.4,0.2,-0.1,y,p,r,0.5);
        expect(y==0.4 && p==0.2 && r==-0.1,"unchanged angles are returned exactly");
        y=0.5;p=0;r=0;blend_angles(0.1,0,0,y,p,r,0.5);
        expect(std::abs(y-0.3)<1e-9 && std::abs(p)<1e-9 && std::abs(r)<1e-9,"yaw midpoint");
        y=-pi+0.05;p=0;r=0;blend_angles(pi-0.05,0,0,y,p,r,0.5);
        expect(std::abs(std::abs(y)-pi)<1e-9,"yaw takes the short way across 180 degrees");
        y=0;p=0.3;r=0.6;blend_angles(0,0.1,0.2,y,p,r,0.5);
        // A rotation midpoint is not exactly the angle average: for this large
        // one-field change (11 degrees of pitch and 23 of roll) yaw moves 0.010 rad.
        expect(std::abs(p-0.2)<0.02 && std::abs(r-0.4)<0.02 && std::abs(y)<0.02,"pitch and roll midpoints");
        // A loop over the top: Euler angles jump, the rotation does not.
        double ya=0,pa=1.55,ra=0, yb=pi,pb=1.55,rb=pi; // just past vertical, seen from the other side
        double y2=yb,p2=pb,r2=rb;blend_angles(ya,pa,ra,y2,p2,r2,0.5);
        const auto nose=view_axis_offset({},y2,p2,r2,{0,0,1});
        expect(nose.y>0.999,"a loop through vertical stays pointing up instead of swinging round");
        for(double t:{0.0,0.25,0.75,1.0}) {
            double yy=0.9,pp=-0.3,rr=0.25;blend_angles(0.7,-0.2,0.15,yy,pp,rr,t);
            const double want_y=0.7+0.2*t,want_p=-0.2-0.1*t,want_r=0.15+0.1*t;
            expect(std::abs(yy-want_y)<0.02 && std::abs(pp-want_p)<0.02 && std::abs(rr-want_r)<0.02,
                   "small turns follow the angles, t="+std::to_string(t));
        }
    }
    {
        // Synthetic tracking shot. The body settles while steering continues.
        using Track=FrameInterpolation::Track;
        using Point=steering::Vector;
        Track a{0,100,150,{0,10,0},{},{256,512,0},110};
        Track b{0,110,150,{10,30,0},{},{256,-256,0},140};
        expect(a.across_body(b,108)==Point{8,26,0},"before body update");
        expect(a.across_body(b,110)==Point{10,30,0},"at body update");
        expect(a.across_body(b,111)==Point{11,29,0},"after body update");
        auto turn=b;
        turn.last=114;turn.position={14,26,0};turn.velocity={0,-512,0};
        expect(a.across_body(turn,112)==Point{12,28,0},"body then steering");
        expect(a.across_body(turn,115)==Point{14,24,0},"after both updates");
        a.next=106;b.position={10,26,0};
        expect(a.across_body(b,108)==Point{8,24,0},"steering then body");
        expect(!a.across_body(a,108),"same body deadline");
        a.next=150;
        expect(!a.across_body(b,110),"discontinuous endpoint");
        a.body=0;
        expect(!a.across_body(b,108),"untimed actor");
    }
    std::cout<<checks-failures<<" of "<<checks<<" frame interpolation checks passed\n";
    return failures?1:0;
}
