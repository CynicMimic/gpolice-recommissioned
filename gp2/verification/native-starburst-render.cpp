#include "session.hpp"
#include "hud-presentation.hpp"
#include <iostream>
#include <algorithm>
using namespace woj::mission;
int main(int argc,char**argv)try {
 const auto presentation = fixture_hud_presentation(argc, argv);
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);auto* window=SDL_CreateWindow("Private Starburst check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!window||!SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
 const std::filesystem::path assets=argv[1],out=argv[2];std::filesystem::create_directories(out);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,true);Renderer renderer(window,world,assets/"hud.bin");
 renderer.set_presentation(presentation);
 if(s.flight.inventory.vehicle!=PlayerVehicle::corsair)throw std::runtime_error("Expected ordinary Corsair mission inventory");s.field(1);if(s.panel.screen!=Screen::flight)throw std::runtime_error("Briefing input did not enter flight");
 int cycle_count=0;while(s.flight.inventory.secondary!=2&&cycle_count<7){s.field(1<<11);for(int n=0;n<20;++n)s.field(0);++cycle_count;}if(s.flight.inventory.secondary!=2||s.flight.inventory.slots[2]<=0)throw std::runtime_error("Starburst not available through normal secondary cycling");
 std::cout<<"normal_entry_cycles "<<cycle_count<<" starburst_ammo "<<s.flight.inventory.slots[2]<<'\n';
 // Retain the loaded mission/player/assets. Make two stationary target fixtures
 // so bounded pad sequences exercise Session classification, Flight launch and HUD.
 std::vector<int> ids;for(auto&a:s.scenario.actors){a.active=false;if(a.id!=s.scenario.player_id&&a.model&&world.model_radii.count(a.model)&&ids.size()<2)ids.push_back(a.id);}if(ids.size()!=2)throw std::runtime_error("Missing mission target fixtures");
 for(int id:ids){auto&a=s.scenario.actors[id];a.active=true;a.destroyed=false;a.actor_class=6;a.requires_scan=false;a.target_classified=true;a.side=2;a.hostile=true;a.radius=1000;a.collision_half={1000,1000,1000};a.hull=a.max_hull=1000000;}
 const auto origin=s.flight.position;s.scenario.civilians.slots.clear();s.panel.radio.clear();s.panel.external=false;
 auto field=[&](unsigned pad,int aim){if(s.panel.screen==Screen::training){s.field(0);s.field(1);}s.flight.position=origin;s.flight.velocity={};s.flight.yaw=s.flight.pitch=s.flight.roll=0;s.flight.corsair.basis={16384,0,0,0,16384,0,0,0,16384};for(int i=0;i<2;++i){auto&a=s.scenario.actors[ids[i]];a.active=true;a.destroyed=false;a.position={origin.x+(i==aim?0:45000),origin.y+646,origin.z+150000};a.velocity={};}s.field(pad);};
 auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> p(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;};
 auto pixels=[](const auto&a,const auto&b){int n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
 auto capture=[&](const char*name){const int count=s.flight.armament.lock_count;if(!count){std::cerr<<"screen "<<int(s.panel.screen)<<" aimed "<<s.flight.aimed_actor<<" slot "<<s.flight.inventory.secondary<<" clock "<<s.flight.armament.clock<<" targets "<<s.flight.target_projections().size()<<"\n";for(const auto&t:s.flight.target_projections())if(std::find(ids.begin(),ids.end(),t.id)!=ids.end())std::cerr<<t.id<<" xy "<<t.x<<","<<t.y<<" vis "<<t.visible<<" depth "<<t.depth<<" class "<<t.classification<<"\n";throw std::runtime_error("No locks at HUD checkpoint");}frame();auto full=frame();s.flight.armament.lock_count=0;auto empty=frame();s.flight.armament.lock_count=count;const int changed=pixels(full,empty);if(changed<8)throw std::runtime_error("Missing multi-lock HUD pixels");const auto repeat=frame();if(pixels(full,repeat)>16)throw std::runtime_error("HUD presentation advanced lock age");renderer.capture(out/(std::string(name)+".ppm"));std::cout<<name<<" locks "<<count<<" HUD_pixels "<<changed<<'\n';};
 for(int n=0;n<60;++n){field(256,n<30?0:1);if(n==25)capture("collecting");}
 const auto& a=s.flight.armament;std::vector<int> expected(a.locked.begin(),a.locked.begin()+a.lock_count);if(expected.size()<2||expected.size()>7||std::find(expected.begin(),expected.end(),ids[0])==expected.end()||std::find(expected.begin(),expected.end(),ids[1])==expected.end())throw std::runtime_error("Expected partial multi-target collection");capture("partial");std::reverse(expected.begin(),expected.end());const int ammo=s.flight.inventory.slots[2];std::vector<int> actual;
 for(int n=0;n<40;++n){field(0,1);for(const auto& req:s.flight.armament.requests)if(req.type==19)actual.push_back(req.target);for(const auto& shot:s.flight.projectiles)if(shot.type==19&&shot.age<.021&&std::find(ids.begin(),ids.end(),shot.target_id)==ids.end())throw std::runtime_error("Flight dropped Starburst launch target");}
 // Release can itself collect a final lock at the next source polling boundary.
 if(actual.size()==expected.size()+1)expected.insert(expected.begin(),ids[1]);if(actual!=expected||s.flight.inventory.slots[2]!=ammo-1||s.flight.armament.lock_count)throw std::runtime_error("Partial release target/order/ammo mismatch");std::cout<<"partial_release_targets";for(int id:actual)std::cout<<' '<<id;std::cout<<'\n';
 for(int n=0;n<220;++n)field(0,0);const int full_ammo=s.flight.inventory.slots[2];unsigned shots=0;bool full_seen=false;for(int n=0;n<145;++n){field(256,(n/30)%2);for(const auto&r:s.flight.armament.requests)shots+=r.type==19;if(!full_seen&&s.flight.armament.lock_count==8){capture("full");full_seen=true;}}
 if(!full_seen||shots!=8||s.flight.inventory.slots[2]!=full_ammo-1||s.flight.armament.lock_count)throw std::runtime_error("Full eight-lock automatic salvo mismatch");std::cout<<"full_salvo_shots "<<shots<<" ammo_spent "<<full_ammo-s.flight.inventory.slots[2]<<'\n';
 for(int n=0;n<220;++n)field(0,0);for(int id:ids)s.scenario.actors[id].side=0;for(int n=0;n<40;++n)field(256,0);if(s.flight.armament.lock_count)throw std::runtime_error("Blue classified target accepted Starburst lock");std::cout<<"classified_blue_locks 0\nPASS bounded normal-entry Starburst control and HUD\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
