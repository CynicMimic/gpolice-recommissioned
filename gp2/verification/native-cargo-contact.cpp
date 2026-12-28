// Controlled tug approach and E23. Input from retail-cargo-contact.py.
#include "session.hpp"
#include <array>
#include <iostream>
#include <vector>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void check(Scenario& s) {
        const auto& contact=s.triggers.at(23);
        auto& tug=s.actors.at(9);
        auto& cargo=s.actors.at(7);
        const auto& tables=*s.steering_tables_;
        if(contact.test!=4 || contact.args[0]!=9 || contact.args[1]!=7 ||
           tug.steering.type!=189 || cargo.steering.type!=163)
            throw std::runtime_error("Expected Supply Raid");
        const auto basis=steering::heading_matrix(tables,32768);
        int dz,pending,hit,remains,again,rows=0;
        while(std::cin>>dz>>pending>>hit>>remains>>again) {
            auto& driver=tug.steering;
            driver.approach_gap=22000;
            driver.approach_flags=0;
            driver.position={0,0,dz};
            tug.position={0,0,double(dz)};
            cargo.position={};
            steering::Vector goal{};
            steering::approach_cargo(driver,tables,goal,basis,true);
            if(driver.cargo_contact!=bool(pending) || s.matches(contact)!=bool(hit) ||
               driver.cargo_contact!=bool(remains) || (hit && (s.event_first!=9 || s.event_second!=7)) ||
               s.matches(contact)!=bool(again))
                throw std::runtime_error("Cargo contact at "+std::to_string(dz));
            ++rows;
        }
        if(rows!=9 || !std::cin.eof())throw std::runtime_error("Incomplete approach cases");
        const auto& arrival=s.triggers.at(27);
        for(int z:{4748905,4730539,4730538,5078015,5078016}) {
            tug.position={6498979,31707,double(z)};
            if(s.matches(arrival)!=(z>=4730539 && z<=5078015))
                throw std::runtime_error("Tug return at "+std::to_string(z));
        }
        // An offset area and an unrelated waypoint must leave contact pending.
        auto offset=contact;
        offset.test=31;
        offset.args.resize(8,0);
        tug.steering.cargo_contact=true;
        if(s.matches(offset) || s.matches(arrival) || !tug.steering.cargo_contact)
            throw std::runtime_error("Unrelated trigger consumed cargo contact");
        auto outside=contact;
        outside.test=5;
        if(s.matches(outside) || tug.steering.cargo_contact || !s.matches(outside))
            throw std::runtime_error("Outside cargo contact");
        // retail-supply-loss.py captures the subject selected by E24 before
        // the failure actions remove the rest of the train.
        const auto& loss=s.triggers.at(24);
        const std::vector<int> containers{5,6,7};
        if(loss.test!=19 || loss.args.at(1)!=0 || s.members(loss.args.at(0))!=containers)
            throw std::runtime_error("Expected the Supply Raid cargo group");
        constexpr std::array subjects{-1,5,6,5,7,5,6,5};
        for(unsigned mask=0;mask<subjects.size();++mask) {
            for(unsigned i=0;i<containers.size();++i)
                s.actors.at(containers[i]).active=!(mask&(1u<<i));
            s.event_first=9;
            s.event_second=7;
            if(s.matches(loss)!=(mask!=0) || s.event_first!=subjects[mask] || s.event_second!=-1)
                throw std::runtime_error("Cargo loss mask "+std::to_string(mask));
        }
        std::cout<<rows<<" PAL cargo contacts, second polls, five return probes and eight loss masks matched\n";
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)return 2;
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    const std::filesystem::path assets(argv[1]);
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    game.field(1);
    ScenarioProbe::check(game.scenario);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
