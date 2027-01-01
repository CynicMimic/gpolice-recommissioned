// MSAA's smooth texel borders and cutout outlines (docs/GRAPHICS.md#msaa-texels)
// through the game's own SceneTarget and SceneShader. One turned square, 8 x 8
// texels drawn about nine pixels wide, from the left half of a texture whose
// right half is blue. With the smooth borders on, blue may only be the share
// that a whole pixel at the edge can take: 22 % with four samples, half with two.
#include "graphics.hpp"
#include "../../shared/texel_edges.h"
#include <SDL.h>
#include <SDL_opengl.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace woj::mission;
using woj::display::AntiAliasing;
namespace {
constexpr int size=128;
using Picture=std::vector<unsigned char>;
int checks=0;
void check(bool value,const std::string& why) {if(!value)throw std::runtime_error(why);++checks;}
GLuint texture(bool holes,GLint filter) {
    unsigned char art[8][16][4];
    for(int y=0;y<8;++y)for(int x=0;x<16;++x) {
        const bool odd=(x+y)&1;auto* c=art[y][x];
        c[0]=x<8 && odd && !holes?255:0;c[1]=x<8 && !odd?255:0;c[2]=x>7 || (odd && holes)?255:0;c[3]=x<8 && odd && holes?0:255;
        // Blended texels would mix the hidden colour in: green everywhere, so only an outline can be half dark.
        if(filter==GL_LINEAR) {c[0]=c[2]=0;c[1]=255;}
    }
    GLuint name=0;glGenTextures(1,&name);glBindTexture(GL_TEXTURE_2D,name);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,16,8,0,GL_RGBA,GL_UNSIGNED_BYTE,art);
    return name;
}
enum class Draw {scene,own_alpha,smooth,interface,anisotropic};
Picture draw(AntiAliasing aa,int kind,GLuint art,Draw how=Draw::scene,bool texels=true) {
    const auto caps=query_caps();
    const bool bloom=how==Draw::interface;   // the interface pass belongs to bloom
    SceneTarget target(aa,caps,bloom);check(target.effective()==aa,"the anti-aliasing mode is not available");
    SceneShader::Features features;features.radial=true;features.bloom=bloom;
    if(texels && target.samples()) {features.texels=target.samples();features.texel_filter=kind;features.texel_anisotropy=how==Draw::anisotropic?4:1;}
    std::string why;const auto shader=SceneShader::create(caps,features,why);check(bool(shader),"the scene program: "+why);
    const bool offscreen=target.begin(size,size,false);   // without anti-aliasing the scene is drawn into the window
    check(offscreen==(aa!=AntiAliasing::off),"failed to bind the scene target");
    glViewport(0,0,size,size);glClearColor(0,0,0,1);glDisable(GL_SCISSOR_TEST);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,size,0,size,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glDisable(GL_BLEND);glDisable(GL_FOG);glDisable(GL_CULL_FACE);glDisable(GL_DEPTH_TEST);glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GEQUAL,.5f);
    glBindTexture(GL_TEXTURE_2D,art);glColor3ub(255,255,255);
    shader->begin(how==Draw::interface);
    if(how==Draw::own_alpha)shader->own_alpha(true);
    if(how==Draw::smooth)shader->smooth_sampling(true);
    if(how==Draw::interface)shader->interface_emission(SceneShader::hud_gain);
    glBegin(GL_QUADS);
    for(const auto& [u,v]:{std::pair{-1.f,-1.f},{1.f,-1.f},{1.f,1.f},{-1.f,1.f}}) {
        glTexCoord2f(.25f+.25f*u,.5f+.5f*v);
        glVertex2f(64+37*(u*std::cos(.4f)-v*std::sin(.4f)),64+37*(u*std::sin(.4f)+v*std::cos(.4f)));
    }
    glEnd();shader->end();
    const int rect[]={0,0,size,size};if(offscreen)target.finish(nullptr,rect);
    Picture picture(size*size*3);glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,size,size,GL_RGB,GL_UNSIGNED_BYTE,picture.data());
    check(glGetError()==GL_NO_ERROR,"OpenGL error");
    return picture;
}
// Mixtures of red and green: a texel border. Of one of them and black: an outline.
struct Count {int border=0,outline=0,beside=0;};
Count count(const Picture& p,int beside=1) {
    Count n;
    for(std::size_t i=0;i<p.size();i+=3) {
        const int r=p[i],g=p[i+1],b=p[i+2];
        if(b>beside)++n.beside;
        else if(r>8 && g>8)++n.border;
        else if((r>8 && r<247) || (g>8 && g<247))++n.outline;
    }
    return n;
}
}
int main() try {
    if(SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
    auto* window=SDL_CreateWindow("Private MSAA texel check",0,0,size,size,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    while(glGetError()!=GL_NO_ERROR) {}
    const GLuint art=texture(false,GL_NEAREST),holes=texture(true,GL_NEAREST),soft=texture(true,GL_LINEAR);
    const auto off=count(draw(AntiAliasing::off,TEXEL_MAGNIFIED,art));check(!off.border && !off.outline,"mixed colours without anti-aliasing");
    int ran=0;
    for(const auto aa:{AntiAliasing::msaa2,AntiAliasing::msaa4}) {
        {const SceneTarget probe(aa,query_caps(),false);if(probe.effective()!=aa) {std::cout<<(aa==AntiAliasing::msaa2?2:4)<<"x MSAA: not on this driver\n";continue;}}
        ++ran;
        const auto plain=draw(aa,TEXEL_MAGNIFIED,art,Draw::scene,false),smooth=draw(aa,TEXEL_MAGNIFIED,art);
        const int edge=aa==AntiAliasing::msaa2?130:58;
        const auto before=count(plain,edge),after=count(smooth,edge);
        std::cout<<(aa==AntiAliasing::msaa2?2:4)<<"x MSAA: "<<after.border<<" pixels mix two texels, "<<before.border<<" before; "<<after.outline<<" outline, "
                 <<before.outline<<" before; "<<after.beside<<" show the art beside the polygon's own, "<<before.beside<<" before\n";
        check(after.border>300 && before.border<after.border/8 && after.outline>100 && !after.beside,"the texel borders are not smooth");
        const auto cut_before=count(draw(aa,TEXEL_MAGNIFIED,holes,Draw::scene,false)),cut=count(draw(aa,TEXEL_MAGNIFIED,holes),edge);
        std::cout<<"  cutout: "<<cut.outline<<" outline pixels, "<<cut_before.outline<<" before\n";
        check(!cut.border && !cut.beside,"a cutout showed its hidden colour");
        if(cut.outline<=cut_before.outline*2)std::cout<<"  this driver has no gl_SampleMask: cutouts keep their hard outline\n";
        // Every filter has a program of its own.
        const auto nearest=count(draw(aa,TEXEL_NEAREST,art),edge),anisotropic=count(draw(aa,TEXEL_MAGNIFIED,art,Draw::anisotropic),edge);
        std::cout<<"  nearest: "<<nearest.border<<" pixels mix two texels; anisotropic: "<<anisotropic.border<<"\n";
        check(nearest.border>300 && anisotropic.border>300 && !nearest.beside && !anisotropic.beside,"the nearest or anisotropic program does not smooth");
        // Bilinear (Original) blends its texels itself: outlines only.
        check(draw(aa,TEXEL_LINEAR,art)==plain,"Bilinear (Original) changed an opaque texture");
        const auto soft_before=count(draw(aa,TEXEL_LINEAR,soft,Draw::scene,false)),soft_after=count(draw(aa,TEXEL_LINEAR,soft));
        std::cout<<"  cutout, Bilinear (Original): "<<soft_after.outline<<" outline pixels, "<<soft_before.outline<<" before\n";
        if(cut.outline>cut_before.outline*2)check(soft_after.outline>soft_before.outline*2,"Bilinear (Original) kept a hard outline");
        // Draws with an alpha test of their own, smooth effects and the interface.
        check(count(draw(aa,TEXEL_MAGNIFIED,art,Draw::own_alpha)).border>300,"own_alpha lost the smooth borders");
        for(const auto how:{Draw::smooth,Draw::interface}) {
            const auto with=draw(aa,TEXEL_MAGNIFIED,art,how),without=draw(aa,TEXEL_MAGNIFIED,art,how,false);
            int differ=0,most=0;
            for(std::size_t i=0;i<with.size();++i)if(const int d=std::abs(with[i]-without[i]))++differ,most=std::max(most,d);
            std::cout<<"  "<<(how==Draw::smooth?"smooth sampling":"interface")<<": "<<differ<<" values differ, at most "<<most<<"\n";
            check(!differ,"a draw that is not world art changed");
        }
    }
    std::cout<<checks<<" MSAA texel checks passed on "<<glGetString(GL_RENDERER)<<'\n';
    SDL_DestroyWindow(window);SDL_Quit();return ran?0:77;
} catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
