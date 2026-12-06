#include "../asteroid.hpp"
#include <iostream>
using namespace woj::mission;
template<class V> void print(const V& v) {for(auto n:v)std::cout<<' '<<n;}
void record(const Asteroid& a) {
    std::cout<<a.model<<' '<<a.half<<' '<<a.scale<<' '<<a.tint<<' '<<a.next<<' '<<a.health;
    print(a.position);print(a.velocity);print(a.basis);print(a.angle);print(a.spin);
    std::cout<<'\n';
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const auto tables=load_steering_tables(argv[1]);
    unsigned seed;
    AsteroidPlayer p;
    int count;
    while(std::cin>>seed>>count>>p.accelerating) {
        for(int& n:p.position)std::cin>>n;
        for(int& n:p.velocity)std::cin>>n;
        for(int& n:p.drift)std::cin>>n;
        for(auto& n:p.matrix){int x;std::cin>>x;n=std::int16_t(x);}
        const auto original=p;
        const auto initial_seed=seed;
        Asteroids field;
        field.command(tables,p,seed,count);
        field.command(tables,p,seed,count+1); // Original top-up branch
        for(const auto& a:field.actors)record(a);
        std::cout<<seed<<'\n';
        field.touch(tables,p,field.actors.front().id);
        print(p.velocity);std::cout<<'\n';
        field.damage(tables,p,seed,field.actors.front().id,1001);
        std::cout<<field.actors.size()<<'\n';
        for(std::size_t j=count;j<field.actors.size();++j)record(field.actors[j]);
        std::cout<<seed<<'\n';
        p=original;seed=initial_seed;
        Asteroids moving;
        moving.command(tables,p,seed,1);
        for(int clock:{1000,3500}) {
            if(clock==3500)p.position[0]+=900000;
            moving.step(tables,p,seed,clock);
            const auto& a=moving.actors.front();
            std::cout<<a.next<<' '<<seed;print(a.position);print(a.velocity);std::cout<<'\n';
        }
    }
}
