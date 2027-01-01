#include "room_motion.hpp"
#include "ui_art_pack.hpp"
#include <cmath>
#include <iostream>
#include <string_view>
#include <zlib.h>

namespace woj::mission {
RoomMotion::~RoomMotion() {glDeleteTextures(1,&texture_);}

bool RoomMotion::open() {
    const auto path=ui_art::installed_pack({}, "dispatch-room-v1")/"motion.bin";
    input_.open(path,std::ios::binary|std::ios::ate);
    if(!input_)return false; // Older installs retain the static room.
    const std::streamoff size=input_.tellg();
    input_.seekg(0);
    std::array<char,8> magic{};
    std::array<Uint32,4> format{};
    std::array<Uint32,frames> lengths{};
    input_.read(magic.data(),magic.size());
    input_.read(reinterpret_cast<char*>(format.data()),sizeof format);
    input_.read(reinterpret_cast<char*>(lengths.data()),sizeof lengths);
    for(auto& field:format)field=SDL_SwapLE32(field);
    bool valid=input_ && std::string_view(magic.data(),magic.size())=="WOJROOM1" &&
        format==std::array<Uint32,4>{width,height,rate,frames};
    offsets_[0]=sizeof magic+sizeof format+sizeof lengths;
    for(int i=0;i<frames;++i) {
        const auto length=SDL_SwapLE32(lengths[i]);
        if(!length || length>compressBound(plane_size))valid=false;
        offsets_[i+1]=offsets_[i]+length;
    }
    if(!valid || offsets_.back()!=size) {
        std::cerr<<"[crt] Invalid dispatch animation index in "<<path.u8string()<<", using the static room\n";
        input_.close();
        return false;
    }
    GLint limit=0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
    if(limit<width) {input_.close();return false;}
    glGenTextures(1,&texture_);
    glBindTexture(GL_TEXTURE_2D,texture_);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,width,height,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
    GLint actual_width=0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&actual_width);
    if(actual_width!=width) {
        glDeleteTextures(1,&texture_);texture_=0;
        input_.close();
        std::cerr<<"[crt] Cannot allocate dispatch animation texture, using the static room\n";
        return false;
    }
    pixels_.resize(plane_size);
    std::cerr<<"[crt] Animated dispatch room: 384 frames at 24 Hz\n";
    return true;
}

bool RoomMotion::bind_frame(double seconds) {
    if(!attempted_) {
        attempted_=true;
        if(!open())return false;
    }
    if(!texture_)return false;
    glBindTexture(GL_TEXTURE_2D,texture_);
    const auto frame=static_cast<int>(std::fmod(seconds,frames/double(rate))*rate);
    if(frame==current_)return true;
    packed_.resize(static_cast<std::size_t>(offsets_[frame+1]-offsets_[frame]));
    input_.seekg(offsets_[frame]);
    input_.read(reinterpret_cast<char*>(packed_.data()),packed_.size());
    uLongf length=pixels_.size();
    if(!input_ || uncompress(pixels_.data(),&length,packed_.data(),packed_.size())!=Z_OK ||
       length!=pixels_.size()) {
        std::cerr<<"[crt] Damaged dispatch animation frame "<<frame<<", using the static room\n";
        glDeleteTextures(1,&texture_);texture_=0;
        input_.close();
        return false;
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexSubImage2D(GL_TEXTURE_2D,0,0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,pixels_.data());
    current_=frame;
    return true;
}
}
