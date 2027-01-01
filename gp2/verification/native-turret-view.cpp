// Read one mission's rows from retail-turret-view.py. Supply the captured point
// and camera. Keep the imported model, registration and script subscription.
#include "session.hpp"
#include "effect_visibility.hpp"
#include "turret_view.hpp"
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    int cases=0,shown=0,geometry=0,radii=0,life=0,stream=0,listener=0,draws=0;
    void test(const Scenario& initial,const WorldData& assets) {
        std::string mission;
        while(std::cin>>mission) {
            int id,radius,due,n;
            bool expected;
            unsigned seed,end;
            EffectView view;
            steering::Vector point;
            std::cin>>id>>view.space;
            for(auto& v:point)std::cin>>v;
            std::cin>>radius;
            for(auto& v:view.urban.eye)std::cin>>v;
            for(auto& v:view.urban.projection)std::cin>>v;
            view.orbital.eye=view.urban.eye;
            view.orbital.projection=view.urban.projection;
            if(!(std::cin>>expected>>due>>seed>>n>>end) || due<1 || radius<=0 ||
               (expected ? n!=50 && n!=55 && n!=60 : n!=17))
                throw std::runtime_error("Bad view row");
            auto s=initial;
            if(!s.world_ || !s.world_->retail || s.world_->space!=view.space)
                throw std::runtime_error("Expected matching retail world");
            for(auto& e:s.triggers)e.armed=false;
            s.fired.clear();
            auto& a=s.actors.at(id);
            if(a.actor_class!=5)throw std::runtime_error("Expected turret");
            if(!a.active)s.action({5,{id}});
            s.initialize_ground_turrets(a,0);
            auto& gun=a.ground_turret[0];
            if(!a.active || !gun.initialized)throw std::runtime_error("Missing gun");
            auto world=*s.world_;
            s.world_=&world;
            int calls=0;
            world.effect_visible=[&](Vec3 at,int model,int scale) {
                ++calls;
                const auto it=assets.model_radii.find(model);
                const int size=it==assets.model_radii.end()?0:int(std::int64_t(it->second)*scale/256);
                radii+=size!=radius;
                return view.visible(flight_math::fixed(at),size);
            };
            a.position=flight_math::world_vec(point);
            const int model=turret_root_model(assets,a.shape_tree,a.model);
            a.steering.visible=world.effect_visible(a.position,model,a.drawable_scale);
            gun.next=due;
            const int timer=int(s.triggers.size());
            s.triggers.push_back({38,{1000},{}});
            s.triggers.push_back({10,{id,0},{{0,{timer}}}});
            s.triggers.back().armed=true;
            s.steering_random_=seed;
            s.action_clock_=due-1;
            s.action({7,{id}});
            life+=!a.active || gun.next!=due || !s.fired.empty() || s.steering_random_!=seed;
            if(a.active)s.steer_ground_turrets(a,world,due);
            life+=a.active || !a.destroyed;
            geometry+=view.visible(point,radius)!=expected;
            listener+=s.fired.size()!=1 || s.fired.front()!=timer+1 || !s.triggers[timer].armed ||
                      s.triggers[timer].due!=unsigned(due+1000);
            stream+=calls!=1 || s.steering_random_!=end;
            shown+=expected;
            draws+=n;
            ++cases;
        }
        if(!cases || !std::cin.eof())throw std::runtime_error("No valid input");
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
    q.test(session.scenario,world);
    std::cout<<q.cases<<" cases "<<q.shown<<" visible "<<q.draws<<" draws "
             <<q.geometry<<" view "<<q.radii<<" radii "<<q.life<<" life "
             <<q.listener<<" listener "<<q.stream<<" stream\n";
    return q.geometry || q.radii || q.life || q.listener || q.stream;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 2;
}
