#include "render.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

namespace {
int run(const std::filesystem::path& assets, const std::filesystem::path& capture) {
    const auto world = load_world(assets/"world.bin");
    Vec3 eye;
    double yaw, pitch, roll;
    std::ifstream pose(assets/"camera.txt");
    if (!(pose>>eye.x>>eye.y>>eye.z>>yaw>>pitch>>roll) || world.sky.stars.size()!=371)
        throw std::runtime_error("Invalid orbital camera or scene");
    if (SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window* window=SDL_CreateWindow("Orbital geometry verification",0,0,512,252,
                                        SDL_WINDOW_HIDDEN|SDL_WINDOW_OPENGL);
    if (!window) throw std::runtime_error(SDL_GetError());
    auto context=SDL_GL_CreateContext(window);
    if (!context) throw std::runtime_error(SDL_GetError());
    {
        Renderer renderer(window,world,assets/"hud.bin");
        glViewport(0,0,512,252);
        glClearColor(0,0,0,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        renderer.space_environment(eye,yaw,pitch,roll);
        std::vector<unsigned char> pixels(512*252*3);
        glReadPixels(0,0,512,252,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        std::ofstream out(capture,std::ios::binary);
        out<<"P6\n512 252\n255\n";
        for (int y=251;y>=0;--y) out.write(reinterpret_cast<const char*>(pixels.data()+512*3*y),512*3);
        if (!out || glGetError()!=GL_NO_ERROR) throw std::runtime_error("Orbital frame capture failed");
    }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
}
int main(int argc, char** argv) {
    try {
        if (argc!=3) throw std::runtime_error("Expected an orbital asset directory and a destination PPM");
        return run(argv[1],argv[2]);
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
