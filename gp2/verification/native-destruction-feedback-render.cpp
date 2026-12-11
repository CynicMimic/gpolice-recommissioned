#include "session.hpp"
#include "frame_interpolation.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=3 && !(argc==4 && std::string(argv[3])=="--motion-vectors"))return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);auto* win=SDL_CreateWindow("Private Orion feedback",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!win||!SDL_GL_CreateContext(win))throw std::runtime_error(SDL_GetError());
 const std::filesystem::path assets=argv[1],out=argv[2];std::filesystem::create_directories(out);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,true),headless(world,assets,audio,true);Renderer renderer(win,world,assets/"hud.bin");
 auto tick=[](Session& x,unsigned pad){if(x.panel.screen==Screen::training){x.field(0);x.field(1);}x.field(pad);};s.field(1);headless.field(1);for(int i=0;i<70;++i){tick(s,0);tick(headless,0);}s.panel.radio.clear();headless.panel.radio.clear();
 auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> v(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,v.data());return v;};
 auto diff=[](const auto&a,const auto&b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
 s.panel.camera_shake={};s.panel.destruction_flash={};auto normal=frame();renderer.capture(out/"baseline.ppm");
 const auto physical=s.flight.position;const auto launch=s.flight.forward();const auto base=scene_view(s.flight,false,{});const auto shaken=scene_view(s.flight,false,{},450,450);
 if(std::remainder(shaken.yaw-base.yaw,6.283185307179586)<=0||shaken.pitch>=base.pitch||shaken.eye.x!=base.eye.x||shaken.eye.y!=base.eye.y||shaken.eye.z!=base.eye.z)throw std::runtime_error("Wrong internal shake axis/sign/eye");
 s.panel.camera_shake.trigger(450,0);headless.panel.camera_shake.trigger(450,0);auto shake=frame();renderer.capture(out/"shake.ppm");const auto changed=diff(normal,shake);if(changed<100)throw std::runtime_error("Camera shake invisible");
 const auto stable=frame();if(diff(shake,stable))throw std::runtime_error("Repeated render advanced shake");
 if(s.flight.position.x!=physical.x||s.flight.position.y!=physical.y||s.flight.position.z!=physical.z||s.flight.forward().x!=launch.x||s.flight.forward().y!=launch.y||s.flight.forward().z!=launch.z)throw std::runtime_error("Camera shake altered physical launch pose");
 s.flight.view_mode=4;const auto chase=scene_view(s.flight,true,{}),chase_shake=scene_view(s.flight,true,{},450,450);if(chase.eye.x==chase_shake.eye.x&&chase.eye.y==chase_shake.eye.y&&chase.eye.z==chase_shake.eye.z)throw std::runtime_error("Chase position ignores shake");s.flight.view_mode=2;
 for(int i=0;i<65;++i){tick(s,0);frame();tick(headless,0);const auto&a=s.panel.camera_shake;const auto&b=headless.panel.camera_shake;if(a.amplitude!=b.amplitude||a.yaw!=b.yaw||a.pitch!=b.pitch||a.active!=b.active)throw std::runtime_error("Shake depends on draw frequency");}
 if(s.panel.camera_shake.active)throw std::runtime_error("Shake did not decay to idle");
 const int clock=pal_clock(s.panel.elapsed_fields);s.panel.destruction_flash={};const auto dark=frame();s.panel.destruction_flash.trigger(clock);auto white=frame();renderer.capture(out/"flash-start.ppm");const auto flash=diff(dark,white);if(flash<50000)throw std::runtime_error("White flash invisible");
 s.panel.destruction_flash.start=clock-750;auto half=frame();renderer.capture(out/"flash-half.ppm");unsigned additive=0;for(size_t i=0;i<half.size();i+=3)additive+=(half[i]==std::min(255,int(dark[i])+128)&&half[i+1]==std::min(255,int(dark[i+1])+128)&&half[i+2]==std::min(255,int(dark[i+2])+128));if(additive<50000)throw std::runtime_error("Flash does not add original RGB");
 s.panel.destruction_flash.start=clock-1500;auto expired=frame();if(diff(dark,expired))throw std::runtime_error("Flash survives1500clock boundary");
 // Keep the imported mission stationary and exercise the complete world/HUD pipeline.
 s.panel.destruction_flash={};s.panel.camera_shake={};
 if(argc==4) {
     renderer.set_graphics(woj::display::AntiAliasing::smaa,woj::display::TextureFiltering::trilinear,{},woj::display::Haze::original,true,35);
     if(!renderer.prepare_motion())throw std::runtime_error("GPU motion reconstruction unavailable");
 }
 FrameInterpolation motion;
 auto exposure=[&](double phase) {
     motion.draw(s,renderer,woj::display::BlurMode::remastered,phase);
     std::vector<unsigned char> pixels(640*480*3);
     glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;
 };
 motion.before_field(s,true);++s.fields;
 motion.before_field(s,true);++s.fields;
 const auto stationary=frame(),held=exposure(1);
 for(size_t i=0;i<held.size();++i)if(std::abs(int(held[i])-int(stationary[i]))>2)
     throw std::runtime_error("Remastered blur changed stationary brightness");
 motion.before_field(s,true);++s.fields;
 s.panel.camera_shake.trigger(450,0);
 const auto shock_on=exposure(1);renderer.capture(out/"impact-remastered.ppm");
 const auto sharp=frame();renderer.capture(out/"impact-off.ppm");
 s.panel.camera_shake.blur_shock=false;
 const auto ordinary=exposure(1);
 s.panel.camera_shake.blur_shock=true;
 if(argc==3) {
     // Remastered needs OpenGL 3.0 motion vectors; without them the flight
     // is drawn exactly as with the blur Off.
     if(diff(shock_on,sharp) || diff(ordinary,sharp))throw std::runtime_error("Remastered without motion vectors differs from Off");
     motion.reset();
     std::cout<<"remastered_without_motion_vectors_vs_off 0\n";
     std::cout<<"shake_pixels "<<changed<<" repeated_draw_pixels 0\nheadless_equivalent_fields 65\nflash_pixels "<<flash<<" additive_half_pixels "<<additive<<" expired_pixels 0\nPASS original-axis camera and additive Orion flash rendering\n";
     return 0;
 }
 if(diff(shock_on,ordinary)<100 || diff(shock_on,sharp)<100)
     throw std::runtime_error("Impact shutter did not strengthen the shake");
 // Draw the preceding presentations at each cap, then a shared timestamp at
 // the field boundary. Rendering extra presentations must leave no history.
 for(int rate:{30,60,120}) {
     for(int back=(rate-1)/50;back>0;--back)exposure(1.-50.*back/rate);
     if(diff(exposure(1),shock_on))throw std::runtime_error("Shutter depends on presentation rate");
 }
 motion.reset();
 if(diff(exposure(1),sharp))throw std::runtime_error("Cut retained shutter history");
 std::cout<<"stationary_rgb_max_error <= 2; impact_vs_off "<<diff(shock_on,sharp)
          <<"; impact_vs_ordinary "<<diff(shock_on,ordinary)<<"; repeated_common_field_pixels 0 at 30/60/120 schedules\n";
 std::cout<<"shake_pixels "<<changed<<" repeated_draw_pixels 0\nheadless_equivalent_fields 65\nflash_pixels "<<flash<<" additive_half_pixels "<<additive<<" expired_pixels 0\nPASS original-axis camera and additive Orion flash rendering\n";
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
