// Headless GL fixture for images before mission/world construction. The Python
// verifier supplies a private display, absolute config, asset tree and output.
#define GL_GLEXT_PROTOTYPES 1
#include "loading_art.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace fs=std::filesystem;
namespace {
void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
GLint integer(GLenum key) {GLint result=-1;glGetIntegerv(key,&result);return result;}
void capture(const fs::path& target,int w,int h) {
    std::vector<unsigned char> rgb(std::size_t(w)*h*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
    std::ofstream out(target,std::ios::binary);out<<"P6\n"<<w<<" "<<h<<"\n255\n";
    for(int y=h-1;y>=0;--y)out.write(reinterpret_cast<char*>(rgb.data()+3*w*y),3*w);
    check(bool(out),"Could not write private capture");
}
}

int main(int argc,char** argv) try {
    if(argc!=4)throw std::invalid_argument("Usage: woj-loading-art-check MENU OUTPUT hd|pal");
    const fs::path menu=argv[1],out=argv[2];
    const bool hd=std::string_view(argv[3])=="hd";
    fs::create_directories(out);
    check(SDL_Init(SDL_INIT_VIDEO)==0,SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    if(hd) {
        // Offscreen SDL surfaces can keep their initial backing dimensions
        // across a logical resize. Allocate this full-size framebuffer directly.
        SDL_Window* large=SDL_CreateWindow("Private Full HD loading art",0,0,1920,1080,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
        check(large,SDL_GetError());
        SDL_GLContext large_context=SDL_GL_CreateContext(large);check(large_context,SDL_GetError());
        {
            woj::mission::LoadingArt portrait(menu,14);
            for(int step:{0,50,100}) {
                portrait.draw(large,step/100.f);
                capture(out/("1080-"+std::to_string(step)+".ppm"),1920,1080);
            }
        }
        SDL_GL_DeleteContext(large_context);SDL_DestroyWindow(large);
    }
    SDL_Window* window=SDL_CreateWindow("Private loading art",0,0,960,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    check(window,SDL_GetError());
    SDL_GLContext ctx=SDL_GL_CreateContext(window);check(ctx,SDL_GetError());
    const auto* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
    std::cout<<"OpenGL "<<version<<'\n';
    while(glGetError()!=GL_NO_ERROR){} // SDL probes GL_MAJOR_VERSION while making a 1.4 context.
    const bool gl3=version && version[0]>='3';
    GLuint fbo=0,pbo=0,program=0;
    if(gl3) {
        glGenFramebuffers(1,&fbo);
        glGenBuffers(1,&pbo);glBindBuffer(GL_PIXEL_UNPACK_BUFFER,pbo);
        glBufferData(GL_PIXEL_UNPACK_BUFFER,512,nullptr,GL_STREAM_DRAW);
        program=glCreateProgram();const auto shader=glCreateShader(GL_VERTEX_SHADER);
        const char* source="#version 120\nvoid main(){gl_Position=gl_Vertex;}";
        glShaderSource(shader,1,&source,nullptr);glCompileShader(shader);glAttachShader(program,shader);
        glLinkProgram(program);glUseProgram(program);glDeleteShader(shader);
    }
    GLuint t[2]={};glGenTextures(2,t);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,t[0]);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,t[1]);glEnable(GL_TEXTURE_2D);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();glTranslatef(3,4,5);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glScalef(2,3,4);
    glMatrixMode(GL_TEXTURE);glLoadIdentity();glTranslatef(9,8,7);
    glViewport(13,15,19,23);glEnable(GL_DEPTH_TEST);glEnable(GL_BLEND);
    glPixelStorei(GL_UNPACK_ALIGNMENT,8);glPixelStorei(GL_UNPACK_ROW_LENGTH,36);
    glColorMask(GL_FALSE,GL_TRUE,GL_FALSE,GL_FALSE);
    int draws=0;
    for(int pic:{7,12,13,14,15,16}) {
        woj::mission::LoadingArt art(menu,pic);
        for(int step:{0,50,100}) {
            if(gl3)glBindFramebuffer(GL_DRAW_FRAMEBUFFER,fbo);
            art.draw(window,step/100.f);
            check(art.high_resolution()==hd,"Wrong source for picture");
            if(gl3) {
                check(integer(GL_DRAW_FRAMEBUFFER_BINDING)==int(fbo),"Lost draw FBO");
                check(integer(GL_PIXEL_UNPACK_BUFFER_BINDING)==int(pbo),"Lost unpack PBO");
                check(integer(GL_CURRENT_PROGRAM)==int(program),"Lost program");
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
            }
            check(integer(GL_ACTIVE_TEXTURE)==GL_TEXTURE1 && integer(GL_TEXTURE_BINDING_2D)==int(t[1]),"Lost texture unit 1");
            glActiveTexture(GL_TEXTURE0);check(integer(GL_TEXTURE_BINDING_2D)==int(t[0]),"Lost texture unit 0");glActiveTexture(GL_TEXTURE1);
            check(glIsEnabled(GL_TEXTURE_2D) && glIsEnabled(GL_DEPTH_TEST) && glIsEnabled(GL_BLEND),"Lost enables");
            check(integer(GL_UNPACK_ALIGNMENT)==8 && integer(GL_UNPACK_ROW_LENGTH)==36,"Lost pixel store");
            check(integer(GL_MATRIX_MODE)==GL_TEXTURE,"Lost matrix mode");
            GLfloat matrix[16];glGetFloatv(GL_TEXTURE_MATRIX,matrix);check(matrix[12]==9 && matrix[13]==8,"Lost texture matrix");
            glGetFloatv(GL_MODELVIEW_MATRIX,matrix);check(matrix[12]==3 && matrix[13]==4,"Lost modelview matrix");
            glGetFloatv(GL_PROJECTION_MATRIX,matrix);check(matrix[0]==2 && matrix[5]==3,"Lost projection matrix");
            GLint vp[4];glGetIntegerv(GL_VIEWPORT,vp);check(vp[0]==13 && vp[3]==23,"Lost viewport");
            GLboolean mask[4];glGetBooleanv(GL_COLOR_WRITEMASK,mask);check(!mask[0] && mask[1] && !mask[2] && !mask[3],"Lost colour mask");
            check(glGetError()==GL_NO_ERROR,"GL error in drawing or state restore");
            capture(out/(std::to_string(pic)+"-"+std::to_string(step)+".ppm"),960,720);
            ++draws;
        }
    }
    {
        woj::mission::LoadingArt original(menu,7,false,false);
        original.draw(window,0);
        check(!original.high_resolution(),"Original mode loaded the remastered emblem");
        capture(out/"7-original.ppm",960,720);
    }
    for(bool orbital:{false,true}) {
        woj::mission::LoadingArt particles(menu,5,orbital);
        const auto tag=orbital?"orbital":"urban";
        for(int n=0;n<2;++n) {
            particles.draw(window,0);
            capture(out/(std::string(tag)+std::to_string(n)+".ppm"),960,720);
            SDL_Delay(75);
            ++draws;
        }
    }
    woj::mission::LoadingArt resized(menu,14);
    resized.draw(window,.25f);
    SDL_SetWindowSize(window,1280,640);SDL_PumpEvents();
    int w=0,h=0;SDL_GL_GetDrawableSize(window,&w,&h);check(w==1280&&h==640,"Private fixture resize failed");
    resized.draw(window,.5f,5,-3);capture(out/"wide.ppm",w,h);
    woj::mission::LoadingArt emblem(menu,7);
    emblem.draw(window,0,5,-3);capture(out/"emblem-wide.ppm",w,h);
    SDL_SetWindowSize(window,1600,1200);SDL_PumpEvents();
    SDL_GL_GetDrawableSize(window,&w,&h);
    check(w==1600 && h==1200,"Emblem fixture resize failed");
    emblem.draw(window,0);capture(out/"emblem-resized.ppm",w,h);
    check(emblem.high_resolution()==hd,"Emblem resize selected wrong source");
    if(hd)draws+=3;
    glDeleteTextures(2,t);
    // GL objects belong to this context through the last LoadingArt destructor.
    std::cout<<draws+4<<" frames including Original mode and resized/offset frames passed\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
