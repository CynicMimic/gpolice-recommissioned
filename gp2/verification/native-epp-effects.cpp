#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=3)return 2;
 SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private EPP effect check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 auto context=SDL_GL_CreateContext(window);
 auto assets=std::filesystem::path(argv[1]);auto output=std::filesystem::path(argv[2]);std::filesystem::create_directories(output);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session session(world,assets,audio,false);
 for(int n=0;n<700;++n)session.field(0);
 auto view=session.scenario.scriptedView();if(!view)throw std::runtime_error("Expected scripted movie view");
 for(auto& actor:session.scenario.actors)actor.model=0;session.scenario.civilians.slots.clear();
 for(auto& region:world.regions){region.geometry={};region.force_field={};region.replacements.clear();}
 session.panel.radio.clear();session.panel.effects.clear();session.panel.explosions.clear();session.panel.screen=Screen::flight;
 Renderer renderer(window,world,assets/"hud.bin");
 auto snapshot=[&]{renderer.frame(session.scenario,session.flight,session.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
 const auto b=view->basis;const auto eye=view->eye;
 FlightImpact impact;impact.weapon=FlightWeapon::epp;impact.type=0;impact.actor_id=-1;
 impact.position={eye.x+b[6]*18000./16384,eye.y+b[7]*18000./16384,eye.z+b[8]*18000./16384};
 impact.normal={-b[6]/16384.,-b[7]/16384.,-b[8]/16384.};
 epp_contact_effects(session.panel.effects,impact,pal_clock(session.panel.elapsed_fields),session.panel.effect_random);
 if(session.panel.effects.size()!=14)throw std::runtime_error("Missing EPP world layers or secondary sparks");
 for(int n=0;n<5;++n){++session.panel.elapsed_fields;update_mesh_effects(session.panel.effects,pal_clock(session.panel.elapsed_fields));}
 auto first=snapshot();renderer.capture(output/"world-104ticks.ppm");
 session.flight.yaw+=1;session.flight.pitch+=.5;session.flight.roll+=1;
 if(first!=snapshot())throw std::runtime_error("EPP effects depend on unrelated craft attitude");
 auto saved=session.panel.effects;session.panel.effects.clear();auto empty=snapshot();session.panel.effects=saved;
 unsigned changed=0;for(size_t i=0;i<first.size();i+=3)changed+=first[i]!=empty[i]||first[i+1]!=empty[i+1]||first[i+2]!=empty[i+2];
 if(changed<1000)throw std::runtime_error("EPP contact layers invisible");
 for(int n=0;n<15;++n){++session.panel.elapsed_fields;update_mesh_effects(session.panel.effects,pal_clock(session.panel.elapsed_fields));}
 session.panel.effects.erase(std::remove_if(session.panel.effects.begin(),session.panel.effects.end(),[](const MeshEffect& e){return !e.budgeted;}),session.panel.effects.end());
 auto sparks=snapshot();renderer.capture(output/"world-sparks-416ticks.ppm");
 saved=session.panel.effects;session.panel.effects.clear();empty=snapshot();session.panel.effects=saved;
 unsigned spark_pixels=0;for(size_t i=0;i<sparks.size();i+=3)spark_pixels+=sparks[i]!=empty[i]||sparks[i+1]!=empty[i+1]||sparks[i+2]!=empty[i+2];
 if(spark_pixels<20)throw std::runtime_error("Secondary EPP sparks invisible");
 session.panel.effects.clear();impact.actor_id=7;impact.normal={};epp_contact_effects(session.panel.effects,impact,pal_clock(session.panel.elapsed_fields),session.panel.effect_random);
 if(session.panel.effects.size()!=2)throw std::runtime_error("Missing EPP actor layers");
 for(int n=0;n<5;++n){++session.panel.elapsed_fields;update_mesh_effects(session.panel.effects,pal_clock(session.panel.elapsed_fields));}
 snapshot();renderer.capture(output/"actor-104ticks.ppm");
 update_mesh_effects(session.panel.effects,pal_clock(session.panel.elapsed_fields)+700);
 if(!session.panel.effects.empty())throw std::runtime_error("EPP effects did not expire");
 impact.expired=true;epp_contact_effects(session.panel.effects,impact,0,session.panel.effect_random);
 if(!session.panel.effects.empty())throw std::runtime_error("EPP expiry emitted contact layers");
 std::cout<<"epp_world_layers 3 epp_world_sparks 11 epp_actor_layers 2 visible_pixels "<<changed<<" spark_pixels "<<spark_pixels<<" attitude_changes 0 expiry_silent 1\n";return 0;
} catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
