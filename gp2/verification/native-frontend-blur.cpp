#include "frontend_blur.hpp"
#include <SDL.h>
#include <SDL_opengl.h>
#include <array>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
using Pixel=std::array<unsigned char,3>;
void clear(Pixel p) {glDisable(GL_SCISSOR_TEST);glColorMask(1,1,1,1);glClearColor(p[0]/255.f,p[1]/255.f,p[2]/255.f,1);glClear(GL_COLOR_BUFFER_BIT);}
Pixel read(int x=12,int y=10) {Pixel p;glReadPixels(x,y,1,1,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;}
void capture(const char* path) {if(!path)return;std::array<unsigned char,64*48*3> p;glReadPixels(0,0,64,48,GL_RGB,GL_UNSIGNED_BYTE,p.data());std::ofstream f(path,std::ios::binary);f<<"P6\n64 48\n255\n";f.write(reinterpret_cast<const char*>(p.data()),p.size());}
int main(int argc,char** argv) {
 try {
  if(SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,1);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,4);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,0);
  auto* window=SDL_CreateWindow("Private blur verification",0,0,64,48,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
  if(!window)throw std::runtime_error(SDL_GetError());
  auto context=SDL_GL_CreateContext(window);if(!context)throw std::runtime_error(SDL_GetError());
  while(glGetError()!=GL_NO_ERROR) {} // SDL probes optional context capabilities.
  int checks=0;auto check=[&](bool v,const char* text){if(!v)throw std::runtime_error(text);++checks;};
  auto pixel=[&](Pixel expected,const char* text){auto got=read();for(int i=0;i<3;++i)check(std::abs(int(expected[i])-int(got[i]))<=1,text);};
  {
   using Shutter=woj::frontend::FlightExposure;
   Shutter shutter;
   check(shutter.prepare(64,48),"shutter storage ready");
   auto expose=[&](Pixel near,Pixel early,Pixel middle,Pixel present) {
       clear(near);shutter.compose(Shutter::Sample::near,0,0,64,48);
       clear(early);shutter.compose(Shutter::Sample::highlights,0,0,64,48);
       clear(middle);shutter.compose(Shutter::Sample::middle,0,0,64,48);
       clear(present);shutter.compose(Shutter::Sample::present,0,0,64,48);
   };
   const Pixel night{10,53,143};
   expose(night,night,night,night);pixel(night,"stationary exposure retains brightness");
   expose({0,0,0},{255,128,16},{0,0,0},{0,0,0});
   pixel({31,8,0},"bright colours persist longer than dark colours");
   expose({255,255,255},{0,0,0},{0,0,0},{0,0,0});pixel({58,58,58},"near motion sample weight");
   expose({0,0,0},{0,0,0},{0,0,0},{255,255,255});pixel({166,166,166},"sharp leading pose weight");
   woj::frontend::Blur blur;
   clear({64,32,16});blur.composite(0,0,64,48,10,true);pixel({64,32,16},"first frame has black history");
   clear({100,120,140});if(argc>1)capture(argv[1]);
   blur.composite(0,0,64,48,11,true);pixel({116,128,144},"normal additive quarter history");if(argc>2)capture(argv[2]);
   clear({100,120,140});blur.composite(0,0,64,48,11,true);pixel({116,128,144},"repeat present does not accumulate");
   clear({100,120,140});blur.composite(0,0,64,48,12,true,true);pixel({108,124,142},"shock averages completed frames");
   clear({255,255,255});blur.composite(0,0,64,48,13,true);pixel({255,255,255},"feedback saturates");
   clear({100,120,140});blur.composite(0,0,64,48,14,false);pixel({100,120,140},"disabled leaves image unchanged");
   clear({10,20,30});blur.composite(0,0,64,48,15,true);pixel({10,20,30},"re-enable resets feedback");
   clear({100,120,140});blur.composite(0,0,40,30,16,true);pixel({100,120,140},"resize resets history");
   clear({10,20,30});blur.composite(0,0,40,30,1,true);pixel({10,20,30},"rewind resets history");
   clear({30,40,50});blur.reset();blur.composite(0,0,40,30,2,true);pixel({30,40,50},"explicit reset removes feedback");
   clear({100,120,140});glEnable(GL_DEPTH_TEST);glEnable(GL_SCISSOR_TEST);glScissor(3,4,5,6);glMatrixMode(GL_PROJECTION);
   blur.composite(0,0,40,30,3,true);pixel({108,130,153},"scissor does not clip compositor");
   GLint mode=0;glGetIntegerv(GL_MATRIX_MODE,&mode);check(mode==GL_PROJECTION,"matrix mode restored");check(glIsEnabled(GL_DEPTH_TEST),"depth restored");check(glIsEnabled(GL_SCISSOR_TEST),"scissor restored");
   GLint box[4];glGetIntegerv(GL_SCISSOR_BOX,box);check(box[0]==3 && box[1]==4 && box[2]==5 && box[3]==6,"scissor rectangle restored");
   auto active=reinterpret_cast<PFNGLACTIVETEXTUREPROC>(SDL_GL_GetProcAddress("glActiveTexture"));
   GLuint probe=0;glGenTextures(1,&probe);active(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,probe);glEnable(GL_TEXTURE_2D);
   glMatrixMode(GL_TEXTURE);glLoadIdentity();glTranslatef(.25f,0,0);
   blur.composite(0,0,40,30,4,true);
   GLint unit=0,binding=0;GLfloat matrix[16];glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);glGetFloatv(GL_TEXTURE_MATRIX,matrix);
   check(unit==GL_TEXTURE1 && binding==GLint(probe),"active texture and binding restored");check(glIsEnabled(GL_TEXTURE_2D),"secondary texture enable restored");check(matrix[12]==.25f,"secondary texture matrix restored");
   check(shutter.prepare(39,29),"resize shutter to odd dimensions");
   GLint read_buffer=0;glGetIntegerv(GL_READ_BUFFER,&read_buffer);
   glReadBuffer(GL_NONE);
   for(const auto sample:{Shutter::Sample::near,Shutter::Sample::highlights}) {
       shutter.compose(sample,1,1,39,29);
       GLint read=0;glGetIntegerv(GL_READ_BUFFER,&read);
       glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);
       check(read==GL_NONE && unit==GL_TEXTURE1 && binding==GLint(probe),"copy-only tap restores read buffer and texture binding");
   }
   glReadBuffer(GLenum(read_buffer));
   glLoadIdentity();glDeleteTextures(1,&probe);glDisable(GL_TEXTURE_2D);active(GL_TEXTURE0);
   if(reinterpret_cast<const char*>(glGetString(GL_VERSION))[0]>='2') {
    auto create_shader=reinterpret_cast<PFNGLCREATESHADERPROC>(SDL_GL_GetProcAddress("glCreateShader"));
    auto source=reinterpret_cast<PFNGLSHADERSOURCEPROC>(SDL_GL_GetProcAddress("glShaderSource"));
    auto compile=reinterpret_cast<PFNGLCOMPILESHADERPROC>(SDL_GL_GetProcAddress("glCompileShader"));
    auto create_program=reinterpret_cast<PFNGLCREATEPROGRAMPROC>(SDL_GL_GetProcAddress("glCreateProgram"));
    auto attach=reinterpret_cast<PFNGLATTACHSHADERPROC>(SDL_GL_GetProcAddress("glAttachShader"));
    auto link=reinterpret_cast<PFNGLLINKPROGRAMPROC>(SDL_GL_GetProcAddress("glLinkProgram"));
    auto get_program=reinterpret_cast<PFNGLGETPROGRAMIVPROC>(SDL_GL_GetProcAddress("glGetProgramiv"));
    auto use=reinterpret_cast<PFNGLUSEPROGRAMPROC>(SDL_GL_GetProcAddress("glUseProgram"));
    auto delete_shader=reinterpret_cast<PFNGLDELETESHADERPROC>(SDL_GL_GetProcAddress("glDeleteShader"));
    auto delete_program=reinterpret_cast<PFNGLDELETEPROGRAMPROC>(SDL_GL_GetProcAddress("glDeleteProgram"));
    auto vs=create_shader(GL_VERTEX_SHADER),fs=create_shader(GL_FRAGMENT_SHADER),program=create_program();
    const char* vertex="void main(){gl_Position=gl_Vertex;}";const char* fragment="void main(){gl_FragColor=vec4(1.0);}";
    source(vs,1,&vertex,nullptr);compile(vs);source(fs,1,&fragment,nullptr);compile(fs);attach(program,vs);attach(program,fs);link(program);
    GLint linked=0;get_program(program,GL_LINK_STATUS,&linked);check(linked,"state probe shader links");
    use(program);blur.composite(0,0,40,30,5,true);GLint restored=0;glGetIntegerv(GL_CURRENT_PROGRAM,&restored);check(restored==GLint(program),"shader program restored");
    use(0);delete_shader(vs);delete_shader(fs);delete_program(program);
   }
   check(glGetError()==GL_NO_ERROR,"GL API has no errors");
  }
  std::cout<<checks<<" frontend blur checks passed; GL "<<glGetString(GL_VERSION)<<'\n';
  SDL_GL_DeleteContext(context);SDL_DestroyWindow(window);SDL_Quit();
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
