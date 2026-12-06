#include "../collision.hpp"
#include "../steering.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    auto data=load_collision(argv[1]);
    auto tables=load_steering_tables(argv[2]);
    unsigned seed;
    CollisionVector camera;
    if(!(std::cin>>seed>>camera[0]>>camera[1]>>camera[2]))return 2;
    data.prime_debris(camera);
    int draw_count;
    while(std::cin>>camera[0]>>camera[1]>>camera[2]>>draw_count) {
        data.step_debris(tables,camera,draw_count,seed);
        std::cout<<seed<<' '<<data.orbital_region(camera);
        for(int n:data.debris_camera)std::cout<<' '<<n;
        for(const auto& d:data.debris) {
            for(int n:d.position)std::cout<<' '<<n;
            for(int n:d.matrix)std::cout<<' '<<n;
            std::cout<<' '<<d.flags<<' '<<d.pitch<<' '<<d.roll<<' '<<d.tint<<' '<<d.shape<<' '<<int(d.visible);
        }
        // Sample three different active slots per field. Use the original
        // query contracts in raw, Q8 and Q14 units respectively.
        int active=0;
        for(std::size_t i=0;i<data.debris.size() && active<3;++i) {
            const auto& d=data.debris[i];
            if(!d.flags)continue;
            auto p=d.position;
            if(std::abs(p[0])>7900000 || std::abs(p[1])>7900000 || std::abs(p[2])>7900000)continue;
            ++active;
            const int r=data.debris_volumes[i].half[0];
            CollisionVector lo{p[0]-r,p[1]-1000,p[2]-1000},hi{p[0]+r,p[1]+1000,p[2]+1000};
            const auto list=data.candidates(INT32_MAX,lo,hi);
            std::cout<<' '<<i<<' '<<list.size();
            for(const auto* body:list) {
                std::cout<<' '<<body->shape;
                for(int n:body->center)std::cout<<' '<<n;
                for(int n:body->half)std::cout<<' '<<n;
            }
            CollisionVector a{p[0]-r-3000,p[1],p[2]},b{p[0]+r+3000,p[1],p[2]};
            std::cout<<' '<<data.visible(INT32_MAX,a,b);
            for(int& n:a)n*=256;
            const auto hit=data.sweep(INT32_MAX,a,{12000,0,0},12000,{128000,256000,128000},false);
            std::cout<<' '<<hit.tick<<' '<<hit.kind;
            for(int n:hit.normal)std::cout<<' '<<n;
        }
        std::cout<<' '<<active;
        std::cout<<'\n';
    }
}
