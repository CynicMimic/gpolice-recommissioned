// Private GL pixel test for the full-tier renderer's physical-pixel falloff.
// The second layer models radio text composited after the instrument pass.
#define GL_GLEXT_PROTOTYPES
#include "graphics.hpp"
#include "hud_phosphor.hpp"
#include "hud_instruments.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

using namespace woj::mission;
namespace {
void require(bool ok,const char* message) {if(!ok)throw std::runtime_error(message);}
void luminous_bar(float x) {
    scene_gl::interface_emission(SceneShader::hud_gain);
    glColor3ub(0,128,0);glBegin(GL_QUADS);
    glVertex2f(x-5,100);glVertex2f(x,100);glVertex2f(x,120);glVertex2f(x-5,120);glEnd();
    scene_gl::interface_emission(0);
    glColor3ub(0,100,0);glRectf(20,100,25,120);
}
GLuint sentinel_program() {
    GLuint program=glCreateProgram();
    for(auto type:{GL_VERTEX_SHADER,GL_FRAGMENT_SHADER}) {
        auto shader=glCreateShader(type);
        const char* source=type==GL_VERTEX_SHADER?"#version 130\nvoid main(){gl_Position=vec4(0);}":
                                                  "#version 130\nout vec4 c;void main(){c=vec4(0);}";
        glShaderSource(shader,1,&source,nullptr);glCompileShader(shader);glAttachShader(program,shader);glDeleteShader(shader);
    }
    glLinkProgram(program);GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);
    require(ok,"could not link state sentinel");return program;
}
}
int main() try {
    require(std::getenv("WOJ_CONFIG") && std::getenv("XDG_CONFIG_HOME"),"private configuration required");
    require(SDL_Init(SDL_INIT_VIDEO)==0,SDL_GetError());
    request_colour_depth();
    auto* window=SDL_CreateWindow("Private Gaussian HUD pixels",0,0,3840,2160,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    require(window && SDL_GL_CreateContext(window),SDL_GetError());
    require(query_caps().post_processing,"full renderer tier required");
    GLuint framebuffer=0,colour=0,white=0,vao=0;
    glGenFramebuffers(1,&framebuffer);glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
    glGenTextures(1,&colour);glBindTexture(GL_TEXTURE_2D,colour);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,3840,2160,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,colour,0);
    require(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE,"synthetic framebuffer incomplete");
    glGenTextures(1,&white);glBindTexture(GL_TEXTURE_2D,white);
    std::array<unsigned char,4> rgba{255,255,255,255};
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glGenVertexArrays(1,&vao);const GLuint program=sentinel_program();
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,320,0,252,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glDisable(GL_DITHER);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    HudPhosphor phosphor;
    for(int height:{2160,720,2160}) {
        const int width=height*4/3,left=19,bottom=0,y=110*height/252;
        glViewport(left,bottom,width,height);
        glClearColor(20/255.f,20/255.f,20/255.f,1);glClear(GL_COLOR_BUFFER_BIT);
        auto sample=[&](int x){glReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());return int(rgba[1]);};
        auto layer=[&](float x){
            glUseProgram(0);glActiveTexture(GL_TEXTURE0);glDisable(GL_TEXTURE_2D);luminous_bar(x);
            glBindVertexArray(vao);glUseProgram(program);glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,white);
            int draws=0;
            phosphor.draw(white,75,[&]{++draws;luminous_bar(x);});
            require(draws==1,"emissive geometry captured more than once");
            GLint p=0,v=0,f=0,u=0,t=0,vp[4]{},src=0,dst=0;
            glGetIntegerv(GL_CURRENT_PROGRAM,&p);glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&v);
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&f);glGetIntegerv(GL_ACTIVE_TEXTURE,&u);
            glGetIntegerv(GL_TEXTURE_BINDING_2D,&t);glGetIntegerv(GL_VIEWPORT,vp);
            glGetIntegerv(GL_BLEND_SRC_RGB,&src);glGetIntegerv(GL_BLEND_DST_RGB,&dst);
            require(p==int(program) && v==int(vao) && f==int(framebuffer) && u==GL_TEXTURE3 && t==int(white) &&
                    vp[0]==left && vp[2]==width && vp[3]==height && src==GL_SRC_ALPHA && dst==GL_ONE_MINUS_SRC_ALPHA,
                    "HUD pass leaked GL state");
        };
        layer(160);const int edge=left+width/2,core=sample(edge-3);
        require(std::abs(core-179)<=1,"stroke received extra halo inside its core");
        require(sample(left+22*width/320)==100 && sample(left+10*width/320)==20,"background or excluded geometry emitted");
        std::array<int,18> profile{};
        for(int dx=0;dx<int(profile.size());++dx)profile[dx]=sample(edge+dx);
        require(std::is_sorted(profile.rbegin(),profile.rend()),"halo should decay monotonically with distance");
        require(profile.front()>40 && profile.back()==20,"halo failed to reach background smoothly");
        if(height==2160) {
            int distinct=1;for(unsigned i=1;i<profile.size();++i)distinct+=profile[i]!=profile[i-1];
            require(distinct>=12,"banded high-resolution falloff");
        }
        std::printf("%dx%d edge on background 20:",width,height);for(auto v:profile)std::printf(" %d",v);std::puts("");
        layer(80);require(sample(edge-3)==core && sample(edge+1)==profile[1],"second layer reused the first layer's light");
        require(sample(left+width/4+1)>20,"second isolated layer failed to emit");
        // WAYPOINT and its arrows start below full red. Phosphor can push
        // them to the same red limit as the selected weapon.
        glUseProgram(0);glActiveTexture(GL_TEXTURE0);glDisable(GL_TEXTURE_2D);
        for(int intensity:{0,75,100}) {
            glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
            auto markings=[] {
                scene_gl::interface_emission(SceneShader::hud_gain);
                hud_instruments::ink(200);glRectf(70,100,90,120);
                hud_instruments::ink(255);glRectf(150,100,170,120);
                hud_instruments::ink(0,255,0);glRectf(230,100,250,120);
            };
            markings();phosphor.draw(white,intensity,markings);
            for(int x:{width/4,width/2}) {
                sample(left+x);
                require(rgba[0]==(x==width/4 && !intensity?200:255) &&
                        rgba[1]==(intensity==0?10:intensity==75?14:17) &&
                        rgba[2]==rgba[1],"red HUD core lost chroma headroom");
            }
            require(sample(left+3*width/4)==255 && !rgba[0] && !rgba[2],"green HUD ink changed");
        }
        // Dim queue entries and mixed faction colours must pass through.
        // Check the pulse ramp and the half-opacity used by the lock marks.
        auto tint=[](int r,int g,int b,float alpha=1.f) {
            hud_instruments::ink(r,g,b,alpha);
            std::array<GLfloat,4> c{};
            glGetFloatv(GL_CURRENT_COLOR,c.data());
            require(c[3]==alpha,"HUD ink changed opacity");
            return std::array<long,3>{std::lround(c[0]*255),std::lround(c[1]*255),std::lround(c[2]*255)};
        };
        require(tint(90,0,0)==std::array<long,3>{90,0,0},"dim weapon name changed");
        require(tint(255,128,0)==std::array<long,3>{255,128,0},"mixed faction colour changed");
        require(tint(133,0,0,.5f)==std::array<long,3>{133,5,5},"red pulse ramp changed");
        require(glGetError()==GL_NO_ERROR,"OpenGL error");
    }
    glUseProgram(0);glDeleteProgram(program);glDeleteVertexArrays(1,&vao);
    glDeleteFramebuffers(1,&framebuffer);glDeleteTextures(1,&colour);glDeleteTextures(1,&white);
    return 0;
} catch(const std::exception& e) {std::fprintf(stderr,"%s\n",e.what());return 1;}
