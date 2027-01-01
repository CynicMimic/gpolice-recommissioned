#include "session.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

// With just an import directory, observe the original opening camera.
// Otherwise replay a briefing prefix until the specified vehicle appears under a
// tracking camera. Use only the normal digital controls before and after it.
using namespace woj::mission;

int main(int argc,char** argv) try {
    const bool opening=argc==2;
    if(!opening && argc!=4)throw std::runtime_error("Expected IMPORT [PLAIN_PAD ACTOR]");
    const std::filesystem::path assets=argv[1];
    std::ifstream pad;
    if(!opening)pad.open(argv[2]);
    if(!opening && !pad)throw std::runtime_error("Cannot open pad");
    const int requested=opening ? 4 : std::stoi(argv[3]);
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1,opening);
    const auto& scene=game.scenario;
    const auto& craft=game.flight;
    if(opening) {
        const auto& p=craft.position;
        if(craft.inventory.vehicle!=PlayerVehicle::rhino || p.y!=1091 || p.x!=world.spawn.x || p.z!=world.spawn.z)
            throw std::runtime_error("Unexpected initial Rhino pose");
        std::cout<<"authored "<<int(world.spawn.y)<<" placed "<<int(p.y);
        game.field(1); // Confirm the briefing.
        int waiting=0;
        for(int field=1;field<=650;++field) {
            game.field(0);
            if(scene.entry==Scenario::Entry::tracking && craft.rhino.started)
                throw std::runtime_error("Suspension began before camera return");
            if(!craft.rhino.started) {
                if(p.y!=1091 || craft.armament.clock!=20000)
                    throw std::runtime_error("Opening controller advanced under tracking");
                ++waiting;
            } else if(field==waiting+1)std::cout<<" first "<<field<<' '<<int(p.y);
        }
        std::cout<<" after 650 "<<int(p.y)<<'\n';
        if(!craft.rhino.started || std::abs(p.y-682)>1)
            throw std::runtime_error("Suspension did not settle");
        return 0;
    }
    auto tracking=[&] {return scene.player_id==requested && scene.scriptedCamera();};
    for(std::string line;!tracking() && std::getline(pad,line);) {
        std::istringstream run(line);
        std::string op;
        if(!(run>>op) || op!="run")continue;
        unsigned count,mask;
        if(!(run>>count>>std::hex>>mask) || !count || count>1000000 || mask>65535)
            throw std::runtime_error("Invalid pad row");
        while(count-- && !tracking())game.field(mask);
    }
    if(!tracking() || game.panel.screen!=Screen::flight)throw std::runtime_error("Did not reach tracking transfer");
    const auto spawn=craft.position;
    if(craft.inventory.vehicle==PlayerVehicle::rhino &&
       (spawn.y!=(requested==74 ? 33859 : 1091) || scene.actors.at(requested).position.y!=spawn.y))
        throw std::runtime_error("Unexpected transfer height");
    const auto begin=game.fields;
    const auto start_clock=craft.armament.clock;
    auto pose=[&] {
        std::cout<<' '<<game.fields<<' '<<int(craft.position.x)<<' '<<int(craft.position.y)
                 <<' '<<int(craft.position.z)<<' '<<craft.armament.clock;
    };
    std::cout<<"actor "<<requested<<" spawn";
    pose();
    constexpr unsigned held=0x883; // Cross, Square, Right and R1
    unsigned contacts=0;
    while(tracking() && game.fields-begin<1500) {
        game.field(held);
        contacts+=!craft.contacts.empty();
        if(craft.armament.clock!=start_clock || craft.primary_shots || craft.secondary_shots || craft.rhino.started)
            throw std::runtime_error("Controller advanced under tracking");
        if(craft.position.y!=spawn.y)throw std::runtime_error("Vertical motion before control returned");
    }
    if(tracking() || scene.player_id!=requested || game.fields==begin)
        throw std::runtime_error("Expected camera return on the same player");
    const bool drift=craft.position.x!=spawn.x || craft.position.z!=spawn.z;
    if((requested==25)!=drift || (drift && !contacts))
        throw std::runtime_error("Expected contact motion only on the first Tech Staff transfer");
    std::cout<<" return";
    pose();
    std::cout<<" contact-fields "<<contacts;
    std::cout<<" gun "<<craft.inventory.primary<<" charge "<<craft.inventory.slots[craft.inventory.primary];
    // A newly granted Venom laser needs a release to recharge before firing.
    game.field(0);
    for(int i=0;i<49;++i)game.field(held);
    if(craft.armament.clock==start_clock || !craft.primary_shots ||
       (craft.position.x==spawn.x && craft.position.y==spawn.y && craft.position.z==spawn.z))
        throw std::runtime_error("Held controls did not resume");
    std::cout<<" active";
    pose();
    std::cout<<" primary-shots "<<craft.primary_shots<<'\n';
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
