// Bounded neutral route observer. Keep detailed traces private. See docs/PS1-AUDIT.md.
#include "session.hpp"
#include "mission_files.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

int main(int argc,char** argv) try {
    if(argc!=4 || (std::string(argv[2])!="entry" && std::string(argv[2])!="movie"))
        throw std::runtime_error("Usage: woj-audit-route ASSETS entry|movie FIELDS");
    const std::filesystem::path path=argv[1];
    const int limit=std::stoi(argv[3]);
    if(limit<1 || limit>100000)throw std::runtime_error("Invalid field limit");
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    const auto program=decode_program(load_mission_files(path).script);
    auto world=load_world(path/"world.bin");
    MissionAudio audio(path/"audio");
    Session session(world,path,audio,false,{},100000,woj::display::TrafficDensity::high,1,
                    std::string(argv[2])=="entry");
    session.set_civilian_collisions(false);
    auto& g=session.scenario;
    if(g.cinematic!=(std::string(argv[2])=="movie"))throw std::runtime_error("Scene type mismatch");
    // Separate disc declarations from the event IDs actually dispatched.
    for(std::size_t id=0;id<program.events.size();++id) {
        const auto& event=program.events[id];
        std::cout<<"D "<<id<<' '<<event.test;
        for(const auto& action:event.actions)std::cout<<' '<<action.code;
        std::cout<<'\n';
    }
    std::size_t fired=0,messages=0;
    for(int field=0;field<=limit;++field) {
        if(field)session.field(0);
        std::cout<<"F "<<field<<' '<<g.source_clock()<<' '<<g.randomState()<<' '<<g.player_id<<' '
                 <<int(g.entry)<<' '<<int(session.panel.screen)<<' '<<int(g.result)<<' ';
        for(auto state:g.objective)std::cout<<int(state);
        std::cout<<'\n';
        while(fired<g.fired.size()) {
            const int id=g.fired[fired++];
            if(id<0 || std::size_t(id)>=program.events.size())throw std::runtime_error("Bad event ID");
            std::cout<<"E "<<field<<' '<<id<<'\n';
        }
        while(messages<g.messages.size()) {
            const auto& m=g.messages[messages++];
            std::cout<<"M "<<field<<' '<<m.index<<' '<<m.speaker<<' '<<m.bank<<' '<<m.channel<<' '<<m.training<<'\n';
        }
        int i=0;
        for(const auto& car:g.civilians.slots) {
            const auto& road=car.road;
            std::cout<<"C "<<i++<<' '<<car.wake<<' '<<car.flying<<' '<<road.active;
            if(road.active) {
                std::cout<<' '<<road.action<<' '<<road.interval<<' '<<road.speed;
                for(int n:road.position)std::cout<<' '<<n;
                for(int n:road.velocity)std::cout<<' '<<n;
            }
            std::cout<<'\n';
        }
        if(session.panel.screen==Screen::result)break;
    }
    return std::cout ? 0 : 1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
