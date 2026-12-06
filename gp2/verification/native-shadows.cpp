// Synthetic GPU regressions for GP1 stencil coverage adapted to GP2.
#include "shadows.hpp"
#include "graphics.hpp"
#include <SDL.h>
#include <SDL_opengl.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cmath>
using namespace woj::mission;
namespace fs=std::filesystem;
constexpr int W=640,H=480;
int checks=0,failures=0;
void check(bool b,const char* message){++checks;std::cout<<(b?"PASS ":"FAIL ")<<message<<'\n';failures+=!b;}
WorldMesh quad(float x0,float x1,float z0,float z1,float y,float slope=0){
    WorldMesh m;auto v=[&](float x,float z){return WorldVertex{x,y+slope*x,z,0,0,.8f,.8f,.8f};};
    m.vertices={v(x0,z0),v(x1,z0),v(x1,z1),v(x0,z0),v(x1,z1),v(x0,z1)};m.batches.push_back({-1,0,6});return m;
}
void draw(const WorldMesh& m){glBegin(GL_TRIANGLES);for(const auto& v:m.vertices)glVertex3f(v.x,v.y,v.z);glEnd();}
void camera(Vec3 eye){
    const double len=std::sqrt(eye.x*eye.x+eye.y*eye.y+eye.z*eye.z);
    const Vec3 z{eye.x/len,eye.y/len,eye.z/len};const double h=std::hypot(z.x,z.z);
    const Vec3 x{z.z/h,0,-z.x/h},y{-z.y*z.x/h,h,-z.y*z.z/h};
    const double m[]{x.x,y.x,z.x,0,x.y,y.y,z.y,0,x.z,y.z,z.z,0,0,0,0,1};
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(-60,60,-45,45,1,500);
    glMatrixMode(GL_MODELVIEW);glLoadMatrixd(m);glTranslated(-eye.x,-eye.y,-eye.z);
}
using Pixels=std::vector<unsigned char>;
Pixels pixels(){Pixels p(W*H*3);glReadPixels(0,0,W,H,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;}
void save(const fs::path& p,const Pixels& data){std::ofstream f(p,std::ios::binary);f<<"P6\n"<<W<<' '<<H<<"\n255\n";for(int y=H-1;y>=0;--y)f.write(reinterpret_cast<const char*>(data.data()+y*W*3),W*3);}
unsigned diff(const Pixels& a,const Pixels& b,int tolerance=1){unsigned n=0;for(unsigned i=0;i<a.size();i+=3)if(std::abs(int(a[i])-b[i])>tolerance||std::abs(int(a[i+1])-b[i+1])>tolerance||std::abs(int(a[i+2])-b[i+2])>tolerance)++n;return n;}
int main(int argc,char** argv)try{
    if(argc<2 || argc>3)return 2;
    if(argc==3)select_opengl_version(std::stoi(argv[2]));const fs::path out=fs::absolute(argv[1]);fs::create_directories(out);
    SDL_Init(SDL_INIT_VIDEO);request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    auto* window=SDL_CreateWindow("Private stencil checks",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);auto context=SDL_GL_CreateContext(window);
    if(!context)throw std::runtime_error(SDL_GetError());prepare_colour_output();
    const auto caps=query_caps();
    for(auto aa:{woj::display::AntiAliasing::off,woj::display::AntiAliasing::smaa,woj::display::AntiAliasing::msaa4}){
        if(aa!=woj::display::AntiAliasing::off && !caps.framebuffers)continue;
        SceneTarget target(aa,caps);
        Pixels hard_flat;
        for(int soft:{0,6,17}){
            woj::display::Settings cfg;cfg.shadows=5;cfg.shadow_opacity=70;cfg.shadow_softness=soft;
            StencilShadows shadows(cfg);check(shadows.available(),shadows.diagnostic().c_str());
            auto road=quad(-55,55,-45,45,0),sloped_road=quad(-55,55,-45,45,0,.13f),roof=quad(-30,0,-30,30,10),caster=quad(-12,12,-12,12,40);
            // More than 255 overlaps, mixed winding; union must match one quad.
            auto many=caster;for(int i=0;i<300;++i){auto v=caster.vertices;if(i&1)std::swap(v[0],v[2]);many.vertices.insert(many.vertices.end(),v.begin(),v.end());}
            const Vec3 eye{70,90,110};Vec3 active_eye=eye;
            bool own_receiver=false,duplicate_receiver=false,behind_camera=false;double caster_lift=0;
            auto frame=[&](bool shadow,bool upper,bool duplicates,bool sloped,bool reference=false){
                if(target.active())target.begin(W,H);
                glViewport(0,0,W,H);glDisable(GL_SCISSOR_TEST);glDepthMask(GL_TRUE);glColorMask(1,1,1,1);glClearColor(.08,.08,.1,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
                glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_BLEND);glDisable(GL_ALPHA_TEST);glDisable(GL_TEXTURE_2D);glColor3f(.8,.8,.8);camera(active_eye);
                const auto& ground=sloped?sloped_road:road;
                if(shadow)shadows.begin(active_eye,10000);
                if(behind_camera)glTranslated(350,0,550);
                draw(ground);if(shadow){shadows.capture(ground,0,ground.vertices.size(),own_receiver?1:0,0,{});
                    if(duplicate_receiver)shadows.capture(ground,0,ground.vertices.size(),0,0,{});}
                if(upper){glColor3f(.6,.8,.6);draw(roof);if(shadow)shadows.capture(roof,0,6,2,0,{});}
                if(shadow){const auto& m=duplicates?many:caster;glPushMatrix();glTranslated(0,caster_lift,0);
                    shadows.capture(m,0,m.vertices.size(),1,2,{0,40+caster_lift,0},false);glPopMatrix();shadows.finish();}
                if(reference){
                    glDepthMask(GL_FALSE);glDepthFunc(GL_LEQUAL);glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-1,-1);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glColor4f(0,0,0,179/255.f);
                    draw(quad(upper?0:-12,12,-12,12,0,sloped?.13f:0));if(upper)draw(quad(-12,0,-12,12,10));
                    glDisable(GL_BLEND);glDisable(GL_POLYGON_OFFSET_FILL);glDepthMask(GL_TRUE);glDepthFunc(GL_LEQUAL);
                }
                if(target.active())target.finish();return pixels();
            };
            auto plain=frame(false,false,false,false),flat=frame(true,false,false,false);
            check(diff(plain,flat)>100,"flat receiver has visible coverage");
            if(!soft)hard_flat=flat;
            else if(caps.post_processing && caps.stencil_bits>=8)
                check(diff(hard_flat,flat)>100,"the configured feather changes the edge");
            else check(flat==hard_flat,"unsupported feather keeps exact hard coverage");
            behind_camera=true;
            const auto clipped=frame(true,false,false,false);const auto culled=shadows.stats().casters;
            check(culled==0 && clipped==frame(false,false,false,false),"fully clipped receiver skips the caster and preserves colour");
            behind_camera=false;
            auto duplicate_flat=frame(true,false,true,false);check(flat==duplicate_flat,"flat union ignores 600 overlapping triangles");
            auto multi=frame(true,true,false,false),duplicate_multi=frame(true,true,true,false);
            check(multi==duplicate_multi,"mixed heights retain union through all 127-triangle batches");
            if(!soft){const auto expected=frame(false,true,false,false,true);save(out/(std::to_string(int(aa))+"-reference.ppm"),expected);const auto changed=diff(multi,expected);std::cout<<"receiver_reference_pixels "<<changed<<'\n';check(changed<80,"roof blocks the road below; exact visible receiver replay");}
            auto slope=frame(true,false,false,true),slope_off=frame(false,false,false,true);
            check(diff(slope,slope_off)>100,"sloped surface receives shadow");
            own_receiver=true;check(frame(true,false,false,false)==plain,"owner exclusion prevents a self shadow");own_receiver=false;
            duplicate_receiver=true;check(frame(true,false,false,false)==flat,"duplicate receiver triangles darken each sample only once");duplicate_receiver=false;
            caster_lift=1000;check(frame(true,false,false,false)==flat,"offscreen caster above camera still shadows the visible road");caster_lift=0;
            active_eye={1,25,1};
            const auto inside=frame(true,false,false,true),inside_off=frame(false,false,false,true);
            check(diff(inside,inside_off)>100,"camera inside the volume and near-plane clipping retain coverage");
            if(!soft)check(diff(inside,frame(false,false,false,true,true))<80,"inside-volume shadow matches independent projected reference");
            active_eye=eye;
            shadows.toggle();check(frame(true,false,false,false)==plain,"session toggle disables coverage");shadows.toggle();
            check(frame(true,false,false,false)==flat,"session toggle restores the identical shadow");
            check(shadows.available(),"all submissions retain working renderer");
            const auto prefix=std::to_string(int(aa))+"-"+std::to_string(soft);
            save(out/(prefix+"-off.ppm"),plain);save(out/(prefix+"-flat.ppm"),flat);save(out/(prefix+"-multi.ppm"),multi);save(out/(prefix+"-slope.ppm"),slope);
            check(glGetError()==GL_NO_ERROR,"no GL errors after state restoration");
        }
    }
    SDL_GL_DeleteContext(context);SDL_DestroyWindow(window);SDL_Quit();
    std::cout<<checks-failures<<'/'<<checks<<" passed\n";return failures?1:0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
