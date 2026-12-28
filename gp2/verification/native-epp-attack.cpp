// Remote Control. Release the controls as the ally attacks the second wave.
#include "session.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace woj::mission;

static void require(bool ok,const char* message) {
    if(!ok)throw std::runtime_error(message);
}

int main(int argc,char** argv) try {
    if(argc!=3) {
        std::cerr<<"usage: woj-epp-attack-check STORY_3_ASSETS verification/campaign/story-03.pad\n";
        return 2;
    }
    const std::filesystem::path assets=argv[1];
    require(SDL_Init(SDL_INIT_AUDIO)==0,"Cannot initialise audio");
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session game(world,assets,audio,true);
    auto& s=game.scenario;
    const auto fired=[&](int id){return std::find(s.fired.begin(),s.fired.end(),id)!=s.fired.end();};
    const auto warning=[&]{return std::any_of(s.messages.begin(),s.messages.end(),
        [](const auto& m){return m.index==3;});};
    int last=-1,pulse=-1,transport=0,cannon=0,bomber=0;
    const auto advance=[&](unsigned pad){
        game.field(pad);
        for(const auto& shot:s.rounds()) {
            if(shot.shooter!=13 || shot.launch_clock<=last)continue;
            last=shot.launch_clock;
            if(fired(19) && !fired(21)) {
                require(shot.weapon==FlightWeapon::cannon,"Ordinary Attack did not restore guns");
                ++cannon;
                continue;
            }
            require(shot.weapon==FlightWeapon::epp && shot.type==0 && shot.damage==1 &&
                    shot.world_contact && shot.wall_half==100,"Wrong EppAttack projectile");
            require((pulse<0 || last-pulse>=5000) && s.actors.at(13).guns.secondary_ready_at==last+5000,
                    "Wrong EPP deadline");
            pulse=last;
            if(fired(21))++bomber;
            else ++transport;
        }
    };
    std::ifstream in(argv[2]);
    std::string line;
    while(game.fields<7130 && std::getline(in,line)) {
        std::istringstream row(line);
        std::string op;
        int n;
        unsigned pad;
        if(!(row>>op) || op!="run")continue;
        require(bool(row>>n>>std::hex>>pad) && n>0,"Invalid pad run");
        while(n-- && game.fields<7130)advance(pad);
    }
    require(fired(21) && !fired(42),"Expected the second bomber wave");
    while(game.fields<15000 && !fired(42) && !fired(41))advance(0);
    require(transport && cannon && bomber,"Missing a phase of the wingman's orders");
    for(int id:{8,7}) {
        const auto& a=s.actors.at(id);
        require(a.disabled && !a.destroyed && a.hull==1997 && a.epp_resistance==-1,
                "Expected two successive disables with three EPP hits each");
    }
    require(fired(42) && !fired(41) && !warning() && s.objective[2]==ObjectiveState::complete &&
            s.waypointActor()==43,"Wingman did not reach the rearm order");
    std::cout<<"Rearm at field "<<game.fields<<", ally launches "<<transport<<" EPP, "
             <<cannon<<" cannon, "<<bomber<<" EPP\n";
    // Event 41 remains armed until landing. Destroy a disabled bomber to
    // distinguish the weapon correction from suppressing the mission rule.
    // Keep the original 2000-point hit. A -3 hull can also start a
    // falling wreck, which remains in the scene until impact or overkill.
    // Exercise the deterministic destruction path if that branch wins.
    s.damage(8,2000,s.player_id);
    for(int i=0;i<50 && !fired(41);++i)game.field(0);
    if(!fired(41)) {
        const auto& wreck=s.actors.at(8);
        require(wreck.active && !wreck.destroyed && wreck.lethal_stage==3 && wreck.hull<0 &&
                !warning(),"Expected a falling wreck before overkill");
        s.damage(8,401,s.player_id);
        game.field(0);
    }
    require(fired(41) && warning() && s.objective[2]==ObjectiveState::failed,
            "A real bomber kill must still fail the objective");
    std::cout<<"Bomber destroyed before rearm, event 41 and radio 3 at field "<<game.fields<<"\n";
} catch(const std::exception& e) {std::cerr<<e.what()<<"\n";return 1;}
