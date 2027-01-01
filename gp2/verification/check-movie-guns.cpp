// Replay only the active threat checks seen during actual PAL movie playback.
// The first candidate supplies the incoming random state for this callback.
// The remaining candidates must observe the state returned by their predecessor.
#include "steering_duel.hpp"
#include <iostream>
#include <stdexcept>
#include <map>

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)return 2;
    const auto tables=load_steering_tables(argv[1]);
    int movie,actor,when,foe,clear,ready,slot,new_ready,new_slot;
    unsigned saved,bits,input,output,seed=0,spent=0;
    int count=0,shots=0,turns=0,roll=0;
    int last_movie=-1,last_actor=-1,last_turn=-1,state;
    std::map<std::pair<int,int>,steering::Guns> pilots;
    while(std::cin>>movie) {
        steering::Guns current;
        current.role=14;
        std::cin>>actor>>when>>state>>foe>>current.profile>>current.skill;
        for(auto& mount:current.mounts)std::cin>>mount;
        std::cin>>ready>>slot>>saved>>input>>clear;
        steering::Vector delta{};
        steering::Matrix basis{};
        for(auto& x:delta)std::cin>>x;
        for(auto& x:basis)std::cin>>x;
        if(!(std::cin>>bits>>new_ready>>new_slot>>output))throw std::runtime_error("truncated call");
        auto key=std::make_pair(movie,actor);
        if(!pilots.count(key)) {
            current.ready_at=ready;
            current.next_mount=slot;
            pilots[key]=current;
        }
        auto& g=pilots.at(key);
        if(movie!=last_movie || actor!=last_actor || when!=last_turn) {
            ++turns;
            last_movie=movie;last_actor=actor;last_turn=when;
            spent=0;seed=input;
        }
        if(seed!=input || g.profile!=current.profile || g.mounts!=current.mounts ||
           g.skill!=current.skill || g.ready_at!=ready || g.next_mount!=slot || saved!=spent)
            throw std::runtime_error("unexpected input at call "+std::to_string(count+1));
        auto emit=[&](const steering::GunRequest&) {
            ++shots;
            if(state==22 || state==26)++roll;
            for(int i=0;i<3;++i)steering::next_random(seed);
            return true;
        };
        const unsigned result=steering::fire_guns(tables,g,{},basis,delta,when,spent,
            [&]()->unsigned&{return seed;},[&]{return clear!=0;},emit);
        if(result!=bits || g.ready_at!=new_ready || g.next_mount!=new_slot || seed!=output)
            throw std::runtime_error("gun result at call "+std::to_string(count+1));
        spent|=result;
        ++count;
    }
    std::cout<<pilots.size()<<" pilots "<<turns<<" turns "<<count<<" candidates "
             <<shots<<" discharges "<<roll<<" during lethal turns\n";
    return !std::cin.eof() || count!=2422 || pilots.size()!=11 || turns!=914 || shots!=130 || roll!=39;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
