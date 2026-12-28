// Compare a fresh S30 scenario to retail-orbital-structures.py on stdin.
#include "mission_files.hpp"
#include "scenario.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void check(Scenario& s,int id) {
        int hull,side,mask,x,y,z,hx,hy,hz,projectile,strength,now,remaining,due;
        if(!(std::cin>>hull>>side>>mask>>x>>y>>z>>hx>>hy>>hz>>projectile>>strength>>now>>remaining>>due))
            throw std::runtime_error("Incomplete PAL contact");
        for(auto& t:s.triggers)t.armed=false;
        s.fields_=100;
        s.clock=2;
        s.action({5,{id}});
        const auto& a=s.actors.at(id);
        if(s.source_clock()!=unsigned(now) || a.actor_class!=16 || !a.active ||
           a.max_hull!=hull || a.side!=side || a.collision_class!=unsigned(mask) ||
           a.position.x!=x || a.position.y!=y || a.position.z!=z ||
           a.collision_half.x!=hx || a.collision_half.y!=hy || a.collision_half.z!=hz ||
           !(s.objects.at(id).flags&16) ||
           std::count(s.target_registry_.begin(),s.target_registry_.end(),id)!=1)
            throw std::runtime_error("Orbital body differs from PAL");
        const Vec3 allied{322445,633098,-389389},enemy{-244238,37706,402365};
        if(a.orbital_piece(a.model,allied)!=(side==0) || a.orbital_piece(a.model,enemy)!=(side==2)
           || a.orbital_piece(a.model+1,a.position))
            throw std::runtime_error("Wrong orbital compound piece");
        s.damage(id,strength,projectile==64?47:s.player_id,false,projectile==0x800000);
        if(a.hull!=remaining || a.death_until!=due || !a.active || a.destroyed)
            throw std::runtime_error("Orbital damage or timer differs from PAL");
        if(!due)return;
        s.activate(id==86?62:56);
        s.damage(id,100000);
        for(int i=0;i<38;++i)s.tick(.02,s.actors.at(s.player_id).position);
        if(!a.active || a.destroyed || a.death_until!=due)
            throw std::runtime_error("Removed before PAL deadline");
        s.tick(.02,s.actors.at(s.player_id).position);
        if(a.active || !a.destroyed || std::count(s.target_registry_.begin(),s.target_registry_.end(),id) ||
           std::count(s.fired.begin(),s.fired.end(),id==86?62:56)!=1)
            throw std::runtime_error("Wrong bridge removal or mission outcome");
    }
};
}
int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)return 2;
    const auto source=load_mission_files(argv[1]);
    int count=0;
    for(int id;std::cin>>id;) {
        Scenario s(source.script,source.objectives,source.profiles);
        ScenarioProbe::check(s,id);
        ++count;
    }
    if(count!=12 || !std::cin.eof())throw std::runtime_error("Expected twelve PAL contacts");
    std::cout<<count<<" orbital construction, damage and removal checks passed\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
