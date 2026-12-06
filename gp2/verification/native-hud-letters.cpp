// Verify that the native coverages change with the drawable scale, that the
// source cell supplies placement only, and that returning to a scale is stable.
#include "hud_letters.hpp"
#include <SDL.h>
#include <SDL_opengl.h>
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>

int main() try {
    if(!std::getenv("WOJ_CONFIG") || !std::getenv("XDG_CONFIG_HOME"))return 2;
    if(SDL_Init(SDL_INIT_VIDEO)!=0)throw std::runtime_error(SDL_GetError());
    auto* window=SDL_CreateWindow("HUD outline check",0,0,320,240,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    woj::mission::HudLetters letters;
    // A completely filled rectangle, deliberately unlike the outline of O.
    letters.remember_page(4913,24,std::vector<unsigned char>(24*24*4,255));
    auto raster=[&](int scale) {
        if(!letters.draw(scale,'O',4913,0,0,6,6,0,0,6,6))throw std::runtime_error("Missing outline");
        GLint width=0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);
        if(width<6*scale+2)throw std::runtime_error("Magnified a smaller glyph");
        std::vector<unsigned char> alpha(width*width);
        glGetTexImage(GL_TEXTURE_2D,0,GL_ALPHA,GL_UNSIGNED_BYTE,alpha.data());
        const int middle=1+3*scale;
        if(alpha[middle*width+middle]!=0 || *std::max_element(alpha.begin(),alpha.end())<200)
            throw std::runtime_error("O lost its ink or counter");
        const auto edges=std::count_if(alpha.begin(),alpha.end(),[](unsigned char a){return a>0 && a<255;});
        if(!edges || glGetError()!=GL_NO_ERROR)throw std::runtime_error("Failed to rasterize outline coverage");
        std::cout<<scale<<"x glyph, "<<width<<" px texture, "<<edges<<" antialiased texels\n";
        return alpha;
    };
    const auto small=raster(3);
    const auto big=raster(12);
    if(big.size()<=small.size() || raster(3)!=small)throw std::runtime_error("Resize cache mismatch");
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
