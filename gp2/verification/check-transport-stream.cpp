// Use the type, initial gun state, ordered target transforms and clearances
// from retail-transport-stream.py. Feed only the initial random state back
// into the simulation. Keep it across pilot turns, mounts and effects.
#include "transport-roll.hpp"
#include "steering_duel.hpp"
#include "aircraft_death.hpp"
#include <iostream>
#include <stdexcept>

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)return 2;
    const auto tables=load_steering_tables(argv[1]);
    int when,elapsed,visible,state,count,selection,swivel,x,y,z,later,n;
    unsigned before,after,final_seed,seed=0;
    int rows=0,prior=-1,effects=0,guns=0,events=0,puffs=0,candidates=0,shots=0;
    int tag,type=0,groups=0;
    steering::Guns g;
    while(std::cin>>tag) {
        if(!tag) {
            if(groups && prior!=21)throw std::runtime_error("unfinished loss");
            g={};g.role=14;
            std::cin>>type>>g.profile>>g.skill;
            for(auto& mount:g.mounts)std::cin>>mount;
            if(!(std::cin>>g.ready_at>>g.next_mount))throw std::runtime_error("pilot");
            prior=0;
            ++groups;
            continue;
        }
        if(tag!=1 || prior<0 || prior==21 || !(std::cin>>when>>elapsed>>visible>>state>>before
             >>after>>count>>selection>>swivel>>x>>y>>z>>later>>final_seed>>n))
            throw std::runtime_error("incomplete turn");
        if(elapsed<0 || when<elapsed || (visible!=0 && visible!=1) || n<0)
            throw std::runtime_error("invalid deadline or visibility");
        if(!prior)seed=before;
        if(seed!=before)throw std::runtime_error("incoming seed");
        int used=0;
        auto draw=[&] { ++used;return steering::next_random(seed); };
        int expected=26;
        if(!elapsed) {
            if(steering::aircraft_lethal_falls(14,type,false,seed)) {
                expected=22;
                ++used;
            } else {
                expected=21;
                if(visible)for(int i=0;i<50;++i)draw();
            }
        } else if(prior==22) {
            steering::Crash crash;
            steering::start_crash(crash,14,type,when,false,{},seed,true);
            used=3;
        } else {
            const auto effect=transport_roll(elapsed,visible,draw);
            if(effect==RollEffect::remove)expected=21;
            if(effect==RollEffect::smoke)++puffs;
        }
        if(seed!=after || used!=count || state!=expected)
            throw std::runtime_error("effect sequence");
        effects+=used;
        unsigned spent=0;
        int emitted=0,checks=0;
        for(int i=0;i<n;++i) {
            unsigned previous,mask,expected_seed;
            int actor,clear,ready,slot;
            steering::Vector delta{};
            steering::Matrix basis{};
            std::cin>>actor>>previous>>clear;
            for(auto& pos:delta)std::cin>>pos;
            for(auto& value:basis)std::cin>>value;
            if(!(std::cin>>mask>>ready>>slot>>expected_seed) || previous!=spent ||
               actor<0 || (clear!=0 && clear!=1))throw std::runtime_error("candidate");
            const auto bits=steering::fire_guns(tables,g,{},basis,delta,when,spent,
                [&]()->unsigned& { ++checks;return seed; },[&]{return clear!=0;},
                [&](const steering::GunRequest&) {
                    for(int j=0;j<3;++j)steering::next_random(seed);
                    ++emitted;
                    return true;
                });
            if(bits!=mask || g.ready_at!=ready || g.next_mount!=slot || seed!=expected_seed)
                throw std::runtime_error("gun state at "+std::to_string(when)+" actor "+std::to_string(actor));
            spent|=bits;
        }
        if(emitted!=x || checks!=selection || x!=y || y!=z || (state==21 && n))
            throw std::runtime_error("gun sequence");
        for(int i=0;i<later;++i)draw();
        if(seed!=final_seed)throw std::runtime_error("post-event state");
        candidates+=n;
        shots+=emitted;
        guns+=selection+swivel+x+y+z;
        events+=later;
        prior=state;
        ++rows;
    }
    if(!std::cin.eof() || groups!=139 || prior!=21 || rows!=6124 || effects!=21657 ||
       puffs!=2438 || candidates!=7524 || shots!=276 || guns!=3094 || events!=6)
        throw std::runtime_error("incomplete matrix");
    std::cout<<groups<<" histories, "<<rows<<" turns, "<<effects<<" effect draws, "<<puffs
             <<" smoke emissions, "<<candidates<<" candidates, "<<shots<<" discharges, "
             <<guns<<" gun draws and "<<events<<" subsequent draws\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
