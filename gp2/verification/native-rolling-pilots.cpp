// Isolate the original urban pilot queue, including the lethal transition.
// Visibility and the player transform are supplied before each due turn.
#include "session.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace woj::mission {
struct ScenarioProbe {
    int cases=0,turns=0,immediate=0,retired=0,rounds=0,pulses=0;
    int timing=0,state=0,hull=0,gun=0,cooldown=0,random=0;

    template<class T> static void read(T& values) {
        for(auto& v:values)std::cin>>v;
        if(!std::cin)throw std::runtime_error("Incomplete pilot vector");
    }
    static Vec3 vec(steering::Vector p) {
        return {double(p[0]),double(p[1]),double(p[2])};
    }
    int failures() const {return timing+state+hull+gun+cooldown+random;}
    void flight(Scenario s,bool fighter) {
        int id,pattern,start,hp,count,epp;
        unsigned seed;
        std::cin>>id>>pattern>>start>>hp>>epp>>seed;
        for(auto& e:s.triggers)e.armed=false;
        auto& a=s.actors.at(id);
        s.action_clock_=93000;
        if(!a.active)s.action({5,{id}});
        if(!a.active || !s.pilot_orders(a) || s.world_->space || s.player_id!=4)
            throw std::runtime_error("Expected a city pilot with an active player");
        // Hold all independent callbacks, field integration and contacts.
        for(auto& b:s.actors)if(b.id!=id && b.id!=s.player_id)b.active=false;
        auto& player=s.actors[s.player_id];
        player.steering.active=false;
        player.ground_turret={};
        player.velocity={};
        s.has_steering_view_=false;
        s.prepare_aircraft(a,*s.world_);
        a.arn_collision=false;
        auto& c=a.steering;
        auto& m=c.motion;
        read(c.position);read(c.fraction);read(m.velocity);
        std::cin>>c.last_clock;
        read(c.orientation);
        std::cin>>m.pitch>>m.bank>>m.yaw>>a.guns.ready_at>>count;
        if(!std::cin || count<1 || count>102 || hp<1 || hp>a.max_hull)
            throw std::runtime_error("Bad roll conditions");
        a.position=vec(c.position);
        c.next_callback=start;
        a.hull=hp;
        if(epp>=0) {
            s.action_clock_=start-2;
            s.action({51,{id,s.player_id}});
            a.guns.secondary_ready_at=epp?start+epp:0;
        }
        s.action_clock_=start-1;
        s.damage(id,hp+1,s.player_id);
        if(!a.active || a.hull!=-1 || a.orders.acknowledged!=AircraftOrders::crash)
            throw std::runtime_error("Failed to deliver lethal hit");
        s.steering_random_=seed;
        ++cases;
        immediate+=count==1;
        bool reported=false;
        for(int j=0;j<count;++j) {
            int when,visible,motion,expected_hull,next,shots,aimed,deadline,expected_pulses,secondary;
            unsigned after;
            steering::Vector point;
            std::cin>>when>>visible;
            read(point);
            std::cin>>motion>>expected_hull>>next>>after>>shots>>aimed>>deadline>>expected_pulses>>secondary;
            if(!std::cin || (j+1==count)!=(motion==21) || (!next)!=(motion==21))
                throw std::runtime_error("Incomplete pilot turn");
            player.position=vec(point);
            c.visible=visible;
            s.clock=double(when)/1040;
            s.action_clock_=when;
            s.fields_=std::uint64_t(when)*50/1040;
            if(fighter && j==24) {
                const int damage=seed==8?1:2;
                for(int amount:{399,damage,damage})s.damage(id,amount,s.player_id,amount==1);
                if(a.hull!=-400-2*damage || c.state!=21)
                    throw std::runtime_error("Unexpected overkill state");
            }
            const auto old=s.rounds().size();
            const auto prior=failures();
            const auto before=c.next_callback;
            s.steer_all_ground_turrets(*s.world_,when);
            const int fired=int(s.rounds().size()-old);
            int replies=0,secondary_shots=0;
            for(auto k=old;k<s.rounds().size();++k) {
                replies+=s.rounds()[k].paired_target==s.player_id;
                secondary_shots+=s.rounds()[k].weapon==FlightWeapon::epp;
            }
            ++turns;
            rounds+=fired-secondary_shots;
            pulses+=secondary_shots;
            retired+=!a.active;
            timing+=before!=when || c.next_callback!=next;
            state+=c.state!=motion || (motion==21)!=(a.destroyed && !a.active);
            hull+=a.hull!=expected_hull;
            gun+=shots!=fired-secondary_shots || replies!=aimed || expected_pulses!=secondary_shots;
            cooldown+=a.guns.ready_at!=deadline || a.guns.secondary_ready_at!=secondary;
            random+=s.steering_random_!=after;
            if(!reported && prior!=failures()) {
                std::cerr<<"pilot "<<id<<" visibility "<<pattern<<" turn "<<j<<" clock "<<when
                         <<" next "<<next<<"/"<<c.next_callback<<" state "<<motion<<"/"<<c.state
                         <<" hull "<<expected_hull<<"/"<<a.hull<<" rounds "<<shots<<"/"<<fired
                         <<" EPP "<<secondary<<"/"<<a.guns.secondary_ready_at
                         <<" ready "<<deadline<<"/"<<a.guns.ready_at<<" seed "<<after
                         <<"/"<<s.steering_random_<<"\n";
                reported=true;
            }
        }
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2 || SDL_Init(SDL_INIT_AUDIO))return 2;
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    session.field(1);
    ScenarioProbe q;
    std::string kind;
    while(std::cin>>kind) {
        if(kind!="roll" && kind!="fighter")throw std::runtime_error("Unknown pilot case");
        q.flight(session.scenario,kind=="fighter");
    }
    std::cout<<q.cases<<" cases, "<<q.immediate<<" immediate, "<<q.turns<<" callbacks, "
             <<q.retired<<" losses, "<<q.rounds<<" gun rounds, "<<q.pulses<<" EPPs. Mismatches in timing "<<q.timing
             <<", state "<<q.state<<", hull "<<q.hull<<", shots "<<q.gun<<", cooldown "
             <<q.cooldown<<", random "<<q.random<<"\n";
    return q.cases && !q.failures()?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
