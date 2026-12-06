// Compare a public pause/restart with a fresh deployment using identical subsequent controls.
#include "session.hpp"
#include <iomanip>
#include <iostream>
#include <sstream>
using namespace woj::mission;

std::string state(const Session& game) {
    std::ostringstream s;
    s<<std::hexfloat;
    const auto& flight=game.flight;
    s<<int(game.panel.screen)<<' '<<game.panel.elapsed_fields<<' '<<game.panel.world_region<<' '
     <<flight.position.x<<' '<<flight.position.y<<' '<<flight.position.z<<' '<<flight.yaw<<' '
     <<flight.pitch<<' '<<flight.roll<<' '<<flight.hull<<' '<<flight.primary_shots<<' '<<flight.secondary_shots;
    for(auto ammo:flight.inventory.slots)s<<' '<<ammo;
    for(const auto& a:game.scenario.actors)
        s<<' '<<a.active<<' '<<a.destroyed<<' '<<a.hull<<' '<<a.target<<' '<<a.order<<' '
         <<a.position.x<<' '<<a.position.y<<' '<<a.position.z;
    for(int event:game.scenario.fired)s<<' '<<event;
    for(auto objective:game.scenario.objective)s<<' '<<int(objective);
    return s.str();
}
void sample(Session& game) {
    for(int n=0;n<125;++n)
        game.field(game.panel.screen==Screen::training ? unsigned(n%2==0) : n<50?0:129);
}
int main(int argc,char** argv) try {
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO)!=0)return 2;
    const std::filesystem::path assets=argv[1];
    const auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,false);
    const auto start=state(game);
    sample(game);
    const auto first=state(game);
    if(game.panel.screen==Screen::training)game.field(1);
    if(game.panel.screen!=Screen::result) {game.field(0); game.field(8);}
    if(game.panel.screen!=Screen::pause && game.panel.screen!=Screen::result)
        throw std::runtime_error("Could not open the restart screen");
    game.field(0,true);
    if(state(game)!=start)throw std::runtime_error("Restart differs from initial deployment");
    sample(game);
    if(state(game)!=first)throw std::runtime_error("Same input diverged after restart");
    std::cout<<"PASS restart and 125 repeated native input fields\n";
} catch (const std::exception& e) {std::cerr<<e.what()<<"\n";return 1;}
