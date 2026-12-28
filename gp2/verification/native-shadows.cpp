// Synthetic GPU regressions for GP1 stencil coverage adapted to GP2.
#include "shadows.hpp"
#include "graphics.hpp"
#include <SDL.h>
#include <SDL_opengl.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cmath>
#include <map>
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
// The orthographic, fixed-function fixtures cannot detect a rounding
// difference between the city shader and the GL_EQUAL receiver replay.
void city_replay(const GraphicsCaps& caps) {
    std::string why;
    auto scene=SceneShader::create(caps,{},why);
    if(!scene)throw std::runtime_error(why);
    woj::display::Settings cfg;cfg.shadows=5;cfg.shadow_opacity=70;
    StencilShadows shadows(cfg);
    check(shadows.available() && shadows.supports_city_depth(),"city depth replay available");
    constexpr float x=3750000,z=1230000;
    auto road=quad(x-8192,x+8192,z-8192,z+8192,0);
    auto caster=quad(x-3000,x+3000,z-3000,z+3000,1600);
    glViewport(0,0,W,H);glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glFrustum(-327.68,327.68,-253.952,262.144,512,1200434);
    glMatrixMode(GL_MODELVIEW);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);
    glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);glColor3f(.8f,.8f,.8f);
    // This patch lies entirely inside the footprint at every angle. A
    // failed depth match leaves a bright pixel even with perfect stencil.
    std::array<unsigned char,128*96*3> patch;
    auto sample=[&](int expected){
        glReadPixels(W/2-64,H/2-48,128,96,GL_RGB,GL_UNSIGNED_BYTE,patch.data());
        return std::count_if(patch.begin(),patch.end(),[&](int c){return std::abs(c-expected)>1;});
    };
    unsigned plain=0,missed=0;
    for(int i=0;i<24;++i) {
        const double angle=i*3.75,rad=angle*std::acos(-1.)/180,d=8000+i*13;
        const Vec3 eye{x-.8*d*std::sin(rad),.6*d,z+.8*d*std::cos(rad)};
        glLoadIdentity();glTranslated(0,0,-d);glRotated(std::atan2(3.,4.)*180/std::acos(-1.),1,0,0);
        glRotated(angle,0,1,0);glTranslated(-x,0,-z);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
        scene->begin();scene->city_depth(true);shadows.begin(eye,1200434);
        draw(road);shadows.capture(road,0,6,0,0,{});
        shadows.capture(caster,0,6,1,2,{x,1600,z},false);
        plain+=sample(204);
        shadows.finish(true);scene->end();
        missed+=sample(61);
    }
    std::cout<<"city replay mismatched channels "<<plain<<" unshadowed, "<<missed<<" shadowed\n";
    check(!plain && !missed,"solid city shadow stays filled through a perspective turn");
}
int main(int argc,char** argv)try{
    if(argc<2 || argc>3)return 2;
    if(argc==3)select_opengl_version(std::stoi(argv[2]));const fs::path out=fs::absolute(argv[1]);fs::create_directories(out);
    SDL_Init(SDL_INIT_VIDEO);request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    auto* window=SDL_CreateWindow("Private stencil checks",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);auto context=SDL_GL_CreateContext(window);
    if(!context)throw std::runtime_error(SDL_GetError());prepare_colour_output();
    const auto caps=query_caps();
    if(caps.scene_shaders)city_replay(caps);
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
            if(!soft) {
                // Cockpit shadows (docs/SHADOWS.md#cockpit-shadows). The world
                // pass runs as in the game; the cockpit is then drawn in its
                // own eye space, k times its world size about the eye, after a
                // depth clear. Each reference draws the expected darkening in
                // world terms with the same cockpit transform.
                const Vec3 ce{0,15,20};const Vec3 u{0,.6,.8}; // eye, unit vector toward it
                auto lifted=[&](WorldMesh m,double t){for(auto& v:m.vertices){v.x+=float(t*u.x);v.y+=float(t*u.y);v.z+=float(t*u.z);}return m;};
                // cover: 11 units toward the eye, over the same pixels, outside the
                // column (z > 12) and still in front of the near plane.
                const auto inside=quad(-3,3,4,10,8),across=quad(-3,3,8,16,8),cover=lifted(inside,11),behind=lifted(inside,-4);
                const auto upper_roof=quad(-12,12,-12,7,30);
                struct Face {const WorldMesh* mesh;bool painter;GLuint lit=0;};
                auto cockpit_frame=[&](StencilShadows& s,std::vector<Face> faces,double k,bool run,int category,bool roof,
                                       std::vector<WorldMesh> expected){
                    if(target.active())target.begin(W,H);
                    glViewport(0,0,W,H);glDisable(GL_SCISSOR_TEST);glDepthMask(GL_TRUE);glColorMask(1,1,1,1);glClearColor(.08,.08,.1,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
                    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_BLEND);glDisable(GL_ALPHA_TEST);glDisable(GL_TEXTURE_2D);glColor3f(.8,.8,.8);camera(ce);
                    std::array<double,16> view;glGetDoublev(GL_MODELVIEW_MATRIX,view.data());
                    s.begin(ce,10000);draw(road);s.capture(road,0,6,0,0,{});
                    if(roof)s.capture(upper_roof,0,6,3,0,{});
                    s.capture(caster,0,6,1,category,{0,40,0},false);s.finish();
                    glClear(GL_DEPTH_BUFFER_BIT);glMatrixMode(GL_MODELVIEW);glLoadIdentity();glScaled(k,k,k);glMultMatrixd(view.data());
                    const bool on=run && s.cockpit_begin(k);
                    bool painted=false;
                    for(const auto& f:faces)if(f.painter){glDisable(GL_DEPTH_TEST);glColor3f(.5,.7,.9);draw(*f.mesh);if(on)s.cockpit_capture(*f.mesh,0,6,true,f.lit);painted=true;}
                    glEnable(GL_DEPTH_TEST);if(painted)glClear(GL_DEPTH_BUFFER_BIT);
                    for(const auto& f:faces)if(!f.painter){glColor3f(.7,.6,.5);draw(*f.mesh);if(on)s.cockpit_capture(*f.mesh,0,6,false,f.lit);}
                    if(on)s.cockpit_finish();
                    if(!expected.empty()){
                        glDepthMask(GL_FALSE);glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-1,-1);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glColor4f(0,0,0,179/255.f);
                        for(const auto& m:expected)draw(m);
                        glDisable(GL_BLEND);glDisable(GL_POLYGON_OFFSET_FILL);glDepthMask(GL_TRUE);
                    }
                    if(target.active())target.finish();return pixels();
                };
                int failed_cockpit=0;
                auto near=[&](const Pixels& a,const Pixels& b,const char* what){const auto n=diff(a,b);std::cout<<"cockpit_pixels "<<n<<'\n';check(n<80,what);
                    if(n>=80){const auto name=std::to_string(int(aa))+"-cockpit-"+std::to_string(failed_cockpit++);save(out/(name+"-actual.ppm"),a);save(out/(name+"-expected.ppm"),b);}};
                for(double k:{1.,2.}) {
                    const std::vector<Face> one{{&inside,false}};
                    const auto none=cockpit_frame(shadows,one,k,false,3,false,{});
                    const auto full=cockpit_frame(shadows,one,k,true,3,false,{});
                    check(diff(full,none)>100,"a mission craft above shadows the cockpit");
                    near(full,cockpit_frame(shadows,one,k,false,3,false,{inside}),"cockpit shadow covers the whole face inside the column");
                    near(cockpit_frame(shadows,{{&across,false}},k,true,4,false,{}),
                         cockpit_frame(shadows,{{&across,false}},k,false,4,false,{quad(-3,3,8,12,8)}),
                         "cockpit shadow stops at the caster's edge in world units");
                    check(cockpit_frame(shadows,one,k,true,2,false,{})==none,"the player's own craft never shadows its cockpit");
                    near(cockpit_frame(shadows,one,k,true,5,true,{}),cockpit_frame(shadows,one,k,false,5,true,{quad(-3,3,7,10,8)}),
                         "a world roof above the cockpit catches the shadow first");
                }
                near(cockpit_frame(shadows,{{&inside,true},{&cover,true}},2,true,3,false,{}),
                     cockpit_frame(shadows,{{&inside,true},{&cover,true}},2,false,3,false,{}),
                     "a later painted face outside the column hides the shadow under it");
                near(cockpit_frame(shadows,{{&cover,true},{&inside,true}},2,true,3,false,{}),
                     cockpit_frame(shadows,{{&cover,true},{&inside,true}},2,false,3,false,{inside}),
                     "an earlier painted face does not hide a later one's shadow");
                near(cockpit_frame(shadows,{{&inside,true},{&cover,false}},2,true,3,false,{}),
                     cockpit_frame(shadows,{{&inside,true},{&cover,false}},2,false,3,false,{}),
                     "a depth-tested face covers the painted hull's shadow");
                near(cockpit_frame(shadows,{{&inside,false},{&cover,false}},2,true,3,false,{}),
                     cockpit_frame(shadows,{{&inside,false},{&cover,false}},2,false,3,false,{}),
                     "a nearer face outside the column hides the shadow behind it");
                near(cockpit_frame(shadows,{{&inside,false},{&behind,false}},2,true,3,false,{}),
                     cockpit_frame(shadows,{{&inside,false},{&behind,false}},2,false,3,false,{inside}),
                     "a face behind does not hide the nearer face's shadow");
                // A screen: the left half of its texture is lit (alpha 255),
                // so only the right half (x 0 to 3) takes the shadow.
                {
                    GLuint mask=0;glGenTextures(1,&mask);glBindTexture(GL_TEXTURE_2D,mask);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                    const unsigned char texels[4]{255,0,0,0};glPixelStorei(GL_UNPACK_ALIGNMENT,1);
                    glTexImage2D(GL_TEXTURE_2D,0,GL_ALPHA8,2,1,0,GL_ALPHA,GL_UNSIGNED_BYTE,texels);glPixelStorei(GL_UNPACK_ALIGNMENT,4);
                    glBindTexture(GL_TEXTURE_2D,0);
                    auto screen=inside;for(auto& v:screen.vertices){v.u=(v.x+3)/6;v.v=(v.z-4)/6;}
                    near(cockpit_frame(shadows,{{&screen,false,mask}},2,true,3,false,{}),
                         cockpit_frame(shadows,{{&screen,false,mask}},2,false,3,false,{quad(0,3,4,10,8)}),
                         "lit screen texels stay unshaded on a depth-tested face");
                    near(cockpit_frame(shadows,{{&screen,true,mask}},2,true,3,false,{}),
                         cockpit_frame(shadows,{{&screen,true,mask}},2,false,3,false,{quad(0,3,4,10,8)}),
                         "lit screen texels stay unshaded on a painted face");
                    near(cockpit_frame(shadows,{{&screen,true,mask},{&cover,true}},2,true,3,false,{}),
                         cockpit_frame(shadows,{{&screen,true,mask},{&cover,true}},2,false,3,false,{}),
                         "a later painted face still hides a screen's shadow");
                    glDeleteTextures(1,&mask);
                }
                for(int setting:{2,3}) {
                    woj::display::Settings low=cfg;low.shadows=setting;StencilShadows tier(low);
                    const std::vector<Face> one{{&inside,false}};
                    const auto shaded=cockpit_frame(tier,one,2,true,3,false,{}),plain_cockpit=cockpit_frame(tier,one,2,false,3,false,{});
                    if(setting==2)check(shaded==plain_cockpit,"Low draws no cockpit shadow");
                    else check(diff(shaded,plain_cockpit)>100,"Medium draws the cockpit shadow");
                }
                {
                    // The reach test: a cockpit fixed about the eye (a layout
                    // number) measures its reach, about 18.7 units here, from
                    // its first captured frame. Later frames skip the capture
                    // when no caster's footprint comes within it; dx moves
                    // the caster's 24-unit square along x.
                    StencilShadows r(cfg);
                    // One mesh per position for the whole test: the renderer
                    // keys its triangle and bounds cache by the mesh.
                    auto shifted=[&](double dx){auto m=caster;for(auto& v:m.vertices)v.x+=float(dx);return m;};
                    const std::map<int,WorldMesh> moved{{31,shifted(31)},{28,shifted(28)},{-31,shifted(-31)}};
                    auto reach_begin=[&](int dx,int layout,double k){
                        if(target.active())target.begin(W,H);
                        glViewport(0,0,W,H);glDisable(GL_SCISSOR_TEST);glDepthMask(GL_TRUE);glColorMask(1,1,1,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
                        glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);camera(ce);
                        std::array<double,16> view;glGetDoublev(GL_MODELVIEW_MATRIX,view.data());
                        r.begin(ce,10000);draw(road);r.capture(road,0,6,0,0,{});r.capture(moved.at(dx),0,6,1,3,{double(dx),40,0},false);r.finish();
                        glClear(GL_DEPTH_BUFFER_BIT);glMatrixMode(GL_MODELVIEW);glLoadIdentity();glScaled(k,k,k);glMultMatrixd(view.data());
                        const bool on=r.cockpit_begin(k,layout);
                        draw(inside);if(on){r.cockpit_capture(inside,0,6,false);r.cockpit_finish();}
                        if(target.active())target.finish();
                        return on;
                    };
                    check(reach_begin(31,7,2),"a fixed cockpit's first frame is captured to measure its reach");
                    check(!reach_begin(31,7,2),"a caster beyond the measured reach skips the cockpit capture");
                    check(reach_begin(28,7,2),"a caster within the measured reach is captured");
                    check(!reach_begin(-31,7,2),"the reach holds on the other side");
                    check(reach_begin(31,-1,2),"a cockpit that moves about the eye is captured every frame");
                    check(reach_begin(31,7,1),"a new scale measures the reach again");
                    check(reach_begin(31,8,2),"another layout measures its own reach");
                }
                check(shadows.available(),"cockpit passes keep a working renderer");
                check(glGetError()==GL_NO_ERROR,"no GL errors after the cockpit passes");
            }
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
