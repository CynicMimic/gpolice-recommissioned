#include "../steering.hpp"
#include "../steering_traffic.hpp"
#include <iostream>

int main(int argc,char** argv) {
    using namespace woj::mission;
    if(argc!=2)return 2;
    auto tables=load_steering_tables(argv[1]);
    RoadTraffic traffic;
    auto read=[](RoadMap::Point& p){for(auto& v:p)std::cin>>v;};
    char op;
    while(std::cin>>op) {
        if(op=='N') {
            RoadMap::Point p;int rings;std::cin>>traffic.self>>rings;read(p);
            const auto* target=traffic.nearby_target(p,rings);
            std::cout<<(target?target->id:-1)<<'\n';continue;
        }
        if(op=='G') {
            int count;std::cin>>count;traffic.gates.resize(count);
            for(auto& gate:traffic.gates) {read(gate.center);read(gate.half);std::cin>>gate.heading>>gate.open;}
            continue;
        }
        if(op=='V') {
            RoadDriver d;read(d.position);std::cin>>d.heading;
            std::cout<<traffic.civilian_gate_pass(d)<<'\n';continue;
        }
        if(op=='T') {
            RoadDriver d;RoadMap::Point next;
            std::cin>>d.action>>d.heading>>d.remaining>>d.speed>>d.cruise;
            read(d.endpoint);read(next);
            if(!d.sample(tables,next))return 5;
            for(int v:next)std::cout<<v<<' ';
            for(int v:d.endpoint)std::cout<<v<<' ';
            std::cout<<d.yaw<<' '<<d.remaining<<' '<<d.speed<<'\n';
            continue;
        }
        if(op=='P') {
            int count;std::cin>>count;traffic.peers.resize(count);
            for(auto& p:traffic.peers) {
                std::cin>>p.id>>p.speed>>p.following;
                read(p.position);read(p.velocity);read(p.bucket_position);read(p.forward);
            }
            continue;
        }
        if(op=='L') {
            RoadDriver driver;
            StreetSignals s;
            auto& sig=s.active[++s.serial];
            std::cin>>driver.heading>>driver.previous_clock>>sig.phase;
            driver.signal=1;driver.action=19;
            for(int& n:sig.total)std::cin>>n;
            for(int& n:sig.scripted)std::cin>>n;
            bool pass=s.enter(tables.roads,driver);
            std::cout<<int(pass)<<' '<<sig.phase<<' '<<driver.interval<<'\n';
            continue;
        }
        if(op=='D' || op=='A') {
            RoadDriver driver;
            RoadMap::Point target{};
            StreetSignals signals;
            int target_speed,order,approach,admitted,count;
            if(op=='A') {driver.ambient=true;std::cin>>driver.flying>>driver.region>>driver.yaw;read(driver.velocity);}
            std::cin>>traffic.self>>driver.previous_clock>>driver.signal>>driver.signal_direction>>approach>>admitted>>count;
            driver.approaching=approach;driver.admitted=admitted;
            if(driver.signal)driver.signal=count+1-driver.signal;
            for(int i=0;i<count;++i) {
                StreetSignals::Signal sig;
                int id;std::cin>>id>>sig.cell[0]>>sig.cell[1]>>sig.height>>sig.phase;
                for(int& n:sig.total)std::cin>>n;
                for(int& n:sig.scripted)std::cin>>n;
                signals.active[count+1-id]=sig;
            }
            traffic.signals=&signals;
            signals.serial=count;
            std::cin>>target_speed>>order>>driver.heading>>driver.action>>driver.remaining>>driver.speed
                    >>driver.cruise>>driver.clearance;
            read(driver.position);read(target);read(driver.endpoint);
            if(!driver.plan(tables,driver.region,target,target_speed,order==6?RoadOrder::attack:RoadOrder::move,&traffic)) {
                if(op!='A')return 4;
                std::cout<<"-1\n";continue;
            }
            std::cout<<driver.heading<<' '<<driver.action<<' '<<driver.remaining<<' '<<driver.speed<<' '<<driver.interval;
            for(int n:driver.velocity)std::cout<<' '<<n;
            for(int n:driver.endpoint)std::cout<<' '<<n;
            std::cout<<'\n';traffic.signals=nullptr;continue;
        }
        RoadDriver d;RoadMap::Point to{};
        int mode;
        std::cin>>traffic.self>>d.heading>>d.action>>d.speed>>d.cruise>>mode;
        read(d.position);read(d.endpoint);read(to);
        const RoadPeer* result=nullptr;
        if(op=='C')result=traffic.candidate(tables,d.position,d.endpoint,d.heading,mode);
        else if(op=='F') {
            result=traffic.ahead(tables,d,to);
            if(result)d.speed=traffic.yield_speed(d.speed,*result,d.position);
        } else if(op=='O') {
            const int side=traffic.overtake(tables,d,mode);
            std::cout<<side<<' '<<d.speed<<'\n';continue;
        } else return 3;
        std::cout<<(result?result->id:-1)<<' '<<d.speed<<'\n';
    }
}
