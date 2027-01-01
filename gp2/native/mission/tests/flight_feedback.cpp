// A virtual SDL stick and an intercepted Linux event node. Never send a
// command to a physical driver, including on a failed check.
#include "controls.hpp"
#include "flight_events.hpp"
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <linux/input.h>
#include <sys/ioctl.h>

using namespace woj::controls;
using namespace woj::mission;

namespace {
constexpr int device=12345;
const char node[]="/dev/input/event99999";
int opened,closed,started,stopped,removed;
unsigned motor;
bool denied,limited;
ff_effect last;
void require(bool ok,const char* message) {
    if(!ok) {
        std::fprintf(stderr,"FAIL %s\n",message);
        std::exit(1);
    }
}
}

extern "C" {
const char* __wrap_SDL_JoystickPath(SDL_Joystick* stick) {
    require(!std::strcmp(SDL_JoystickName(stick),"GP2 force fixture"),"device selection");
    return node;
}
int __wrap_open(const char* path,int,...) {
    require(!std::strcmp(path,node),"unexpected open");
    ++opened;
    if(denied){errno=EACCES;return -1;}
    return device;
}
int __wrap_close(int fd) {
    require(fd==device,"close");
    ++closed;
    return 0;
}
int __wrap_ioctl(int fd,unsigned long request,...) {
    require(fd==device,"ioctl");
    if(request==EVIOCRMFF){++removed;return 0;}
    va_list args;
    va_start(args,request);
    auto data=va_arg(args,void*);
    va_end(args);
    if(request==EVIOCGID)std::memset(data,0,sizeof(input_id));
    else if(request==EVIOCGEFFECTS)*static_cast<int*>(data)=1;
    else if(request==EVIOCSFF) {
        auto effect=static_cast<ff_effect*>(data);
        effect->id=0;
        last=*effect;
    } else {
        require(_IOC_NR(request)==0x20+EV_FF,"capabilities");
        for(unsigned bit:{FF_SINE,FF_PERIODIC,FF_SAW_DOWN,FF_CONSTANT,FF_SQUARE})
            if(!limited || bit==FF_SINE || bit==FF_PERIODIC)
                static_cast<unsigned char*>(data)[bit/8]|=1u<<(bit%8);
    }
    return 0;
}
ssize_t __wrap_write(int fd,const void* data,size_t length) {
    require(fd==device && length==sizeof(input_event),"write");
    auto event=static_cast<const input_event*>(data);
    require(event->type==EV_FF && event->code==0,"driver slot");
    if(event->value)++started;else ++stopped;
    return length;
}
}

namespace woj::mission {
struct ScenarioProbe {
    static void events() {
        Scenario scene;
        scene.actors.resize(2);
        scene.player_id=0;
        scene.actors[0].hull=100;
        scene.actors[1].hull=50;
        Flight flight{};
        flight.velocity={0,0,100};
        FlightEvents before(scene,flight);
        require(!before.after(scene,flight).motors,"idle");
        ++flight.primary_shots;
        require(before.after(scene,flight).motors==14000,"primary");
        ++flight.secondary_shots;
        require(before.after(scene,flight).motors==30000,"secondary priority");
        --scene.actors[0].hull;
        scene.actors[1].position={1,0,0};
        scene.last_player_attacker=1;
        const auto hit=before.after(scene,flight);
        require(hit.motors==50000 && hit.force.direction==9000,"damage priority and attacker direction");
        flight.contact_damage=1;
        flight.velocity={0,0,-50};
        require(before.after(scene,flight).force.direction==0,"contact overrides stale attacker");
        scene.player_id=1;
        require(!before.after(scene,flight).motors,"vehicle handover");
        scene.player_id=0;
        scene.cinematic=true;
        require(!before.after(scene,flight).motors,"cinematic");
    }
};
}

int main() {
    ScenarioProbe::events();
    const auto off=defaults();
    require(!off.force_feedback && off.force_strength==50,"safe defaults");
    auto invalid=parse("[Controller]\nForceFeedback=maybe\nForceStrengthPercent=101\n");
    require(invalid.problems.size()==2 && !invalid.settings.force_feedback &&
            invalid.settings.force_strength==50,"invalid INI");
    auto enabled=parse("[Controller]\nForceFeedback=1\nForceStrengthPercent=50\n").settings;
    require(enabled.force_feedback && !(enabled==off),"enable INI and equality");
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT,"0x0000/0x0000");
    require(!SDL_Init(SDL_INIT_GAMECONTROLLER),"SDL");
    SDL_VirtualJoystickDesc desc{};
    desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type=SDL_JOYSTICK_TYPE_FLIGHT_STICK;
    desc.naxes=2;desc.nbuttons=4;desc.name="GP2 force fixture";
    desc.Rumble=[](void*,Uint16 low,Uint16){motor=low;return 0;};
    auto index=SDL_JoystickAttachVirtualEx(&desc);
    require(index>=0 && SDL_JoystickIsVirtual(index),"virtual joystick required");
    auto stick=SDL_JoystickOpen(index);
    require(stick,"virtual stick");
    const auto cannon=weapon_pulse(PlayerVehicle::havoc,WeaponEffect::bullet,false);
    {
        Controls input(off,nullptr);
        auto field=[&](Context context=Context::flight) {
            SDL_JoystickUpdate();
            SDL_Event event;
            while(SDL_PollEvent(&event))input.handle(event);
            input.field(context,true);
        };
        field();
        SDL_JoystickSetVirtualButton(stick,0,1);
        field();
        input.feedback(cannon);
        require(!opened && motor==14000,"default rumble");
        input.rumble(0,0);
        input.menu_settings(enabled);
        input.feedback(cannon);
        require(opened==1 && started==1 && !motor,"stick replaces motors");
        require(last.type==FF_PERIODIC && last.u.periodic.waveform==FF_SAW_DOWN &&
                last.u.periodic.magnitude==5734 && last.replay.length==45,"primary strength and duration");
        Flight flight{};
        for(auto vehicle:{PlayerVehicle::havoc,PlayerVehicle::venom,PlayerVehicle::rhino,
                          PlayerVehicle::raptor,PlayerVehicle::corsair}) {
            for(auto effect:{WeaponEffect::bullet,WeaponEffect::laser,WeaponEffect::missile,
                             WeaponEffect::bomb,WeaponEffect::epp}) {
                const int before=started;
                const bool primary=effect==WeaponEffect::bullet;
                input.feedback(weapon_pulse(vehicle,effect,!primary));
                require(started==before+1 && last.replay.length==(primary?45:100),"weapon pulse");
            }
            for(auto effect:{WeaponEffect::wingman,WeaponEffect::ground_team}) {
                const int before=started;
                input.feedback(weapon_pulse(vehicle,effect,true));
                require(started==before,"command has no recoil");
            }
            flight.inventory.vehicle=vehicle;
            flight.yaw=0;
            input.feedback(impact_pulse(flight,{1,0,0}));
            require(last.type==FF_CONSTANT && last.direction==0x4000 && last.replay.length==150 &&
                    last.u.constant.level==13925,"push left");
            flight.yaw=1.5707963267948966;
            input.feedback(impact_pulse(flight,{1,0,0}));
            require(last.direction==0,"push aft");
            input.feedback(impact_pulse(flight,{0,0,1}));
            require(last.direction==0xc000,"push right");
            input.feedback(impact_pulse(flight,{}));
            require(last.type==FF_PERIODIC && last.u.periodic.waveform==FF_SQUARE,"undirected shock");
        }
        field(Context::menu);
        const int count=started;
        input.feedback(cannon);
        require(stopped==1 && started==count,"pause stops and suppresses");
        field();input.feedback(cannon);field(Context::movie);
        require(stopped==2,"movie stop");
        field();input.feedback(cannon);
        SDL_Event lost{};
        lost.type=SDL_WINDOWEVENT;lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
        input.handle(lost);
        input.feedback(cannon);
        require(stopped==3 && started==count+2,"focus loss");
        field();
        auto zero=enabled;zero.force_strength=0;
        input.menu_settings(zero);
        input.feedback(cannon);
        require(closed==1 && removed==1 && motor==14000,"zero strength");
        input.rumble(0,0);
        denied=true;input.menu_settings(enabled);
        input.feedback(cannon);input.feedback(cannon);
        require(opened==2 && motor==14000,"denied node, single probe and rumble fallback");
        input.rumble(0,0);
        denied=false;limited=true;
        enabled.force_strength=100;
        input.menu_settings(enabled);input.feedback(cannon);
        require(last.u.periodic.waveform==FF_SINE && last.u.periodic.magnitude==11468,"sine fallback");
        input.feedback(impact_pulse(flight,{1,0,0}));
        require(motor==50000,"unsupported direction falls back to motors");
        input.feedback(cannon);
        SDL_JoystickClose(stick);
        require(!SDL_JoystickDetachVirtual(index),"detach");
        field();
        require(closed==2 && removed==2,"unplug cleanup");
        limited=false;
        index=SDL_JoystickAttachVirtualEx(&desc);
        stick=SDL_JoystickOpen(index);
        field();SDL_JoystickSetVirtualButton(stick,0,1);field();
        input.feedback(cannon);
        require(opened==4 && stick_connected(),"reconnect");
    }
    require(!stick_connected() && closed==3 && removed==3,"exit cleanup");
    SDL_JoystickClose(stick);
    SDL_JoystickDetachVirtual(index);
    SDL_Quit();
    std::printf("virtual flight stick: %d starts, %d stops, %d removals, %d opens, %d closes\n",
                started,stopped,removed,opened,closed);
}
