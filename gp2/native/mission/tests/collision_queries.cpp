#include "../collision.hpp"
#include <iostream>
#include <string>

// Batch probe for comparison with the original R3000A collision entry points.
int main(int argc,char** argv) {
    using namespace woj::mission;
    if (argc!=2) return 2;
    auto world=load_collision(argv[1]);
    char op;
    while (std::cin>>op) {
        int region=0,ticks=0,ignore=0;
        CollisionVector a{},v{},h{};
        std::cin>>region;
        if(op=='x') {
            for(int& n:a)std::cin>>n;
            std::cout<<world.cross_gate(region,a)<<'\n';
            continue;
        }
        if(op=='p') {
            int source,replacement,cell_kind;
            std::cin>>source>>replacement>>cell_kind;
            for(int& n:a)std::cin>>n;
            world.set_replacement(region,source,replacement,a);
            std::cout<<world.removed_placements[region].count({a[0]>>7,a[2]>>7})<<'\n';
            continue;
        }
        if(op=='r') {
            int model;
            std::cin>>model;
            for(int& n:a)std::cin>>n;
            std::cout<<int(world.set_removed(region,model,a,true))<<'\n';
            continue;
        }
        if(op=='g') {
            int destination,opened;
            std::cin>>destination>>opened;
            world.set_gates(region,destination,opened);
            std::cout<<world.gates.size();
            for(const auto& gate:world.gates) {
                std::cout<<' '<<gate.source<<' '<<gate.ordinal<<' '<<gate.destination
                         <<' '<<int(gate.open)<<' '<<gate.raw_height();
                for(int n:gate.trigger_center())std::cout<<' '<<n;
                for(int n:gate.trigger_half())std::cout<<' '<<n;
            }
            std::cout<<'\n';continue;
        }
        for (int& i:a) std::cin>>i;
        for (int& i:v) std::cin>>i;
        if (op=='b') {
            const auto volumes=world.candidates(region,a,v);
            std::cout<<volumes.size();
            for(const auto* body:volumes) {
                std::cout<<' '<<(body->plane_count ? body->shape : 0);
                for(int j:body->center) std::cout<<' '<<j;
                for(int j:body->half) std::cout<<' '<<j;
            }
            std::cout<<'\n';continue;
        }
        if (op=='i') {
            auto bounced=impact_velocity(a,v);
            std::cout<<bounced[0]<<' '<<bounced[1]<<' '<<bounced[2]<<'\n';continue;
        }
        if(op=='a') {
            for(int& i:h) std::cin>>i;
            int touch;
            std::cin>>touch;
            std::cout<<actor_contact_tick(a,v,h,touch)<<'\n'; continue;
        }
        if (op=='v') {std::cout<<world.visible(region,a,v)<<'\n'; continue;}
        if (op!='s') return 3;
        std::cin>>ticks;
        for (int& i:h) std::cin>>i;
        std::cin>>ignore;
        const auto hit=world.sweep(region,a,v,ticks,h,ignore);
        std::cout<<hit.tick<<' '<<hit.kind;
        for (int i:hit.normal) std::cout<<' '<<i;
        std::cout<<' '<<hit.shape<<'\n';
    }
}
