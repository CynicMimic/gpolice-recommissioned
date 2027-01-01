#pragma once
#include <SDL.h>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace woj::mission {
// SDL's offscreen backend enumerates EGL devices explicitly. On a mixed
// system it can try the hardware device even with LIBGL_ALWAYS_SOFTWARE,
// failing in the driver before a context exists. Select the EGL
// software device by its advertised extension, never by a fixed index.
inline void select_offscreen_software_device() {
    const char* video=SDL_GetHint("SDL_VIDEODRIVER");
    if(!video || SDL_strcmp(video,"offscreen")!=0)return;
    if(!SDL_GetHintBoolean("LIBGL_ALWAYS_SOFTWARE",SDL_FALSE) ||
       SDL_GetHint("SDL_HINT_EGL_DEVICE") || SDL_GetHint("SDL_VIDEO_EGL_DRIVER"))return;
    // Keep EGL optional on systems where SDL supplies a different backend.
    std::unique_ptr<void,decltype(&SDL_UnloadObject)> egl(SDL_LoadObject("libEGL.so.1"),SDL_UnloadObject);
    if(!egl)return;
    using GetProc=void (*(*)(const char*))();
    const auto get=reinterpret_cast<GetProc>(SDL_LoadFunction(egl.get(),"eglGetProcAddress"));
    if(!get)return;
    using Devices=unsigned (*)(int,void**,int*);
    using Query=const char* (*)(void*,int);
    const auto devices=reinterpret_cast<Devices>(get("eglQueryDevicesEXT"));
    const auto query=reinterpret_cast<Query>(get("eglQueryDeviceStringEXT"));
    int count=0;
    if(!devices || !query || !devices(0,nullptr,&count) || count<1)return;
    std::vector<void*> list(count);
    if(!devices(count,list.data(),&count) || count>int(list.size()))return;
    for(int i=0;i<count;++i) {
        constexpr int extensions=0x3055; // EGL_EXTENSIONS
        const char* text=query(list[i],extensions);
        if(!text)continue;
        std::istringstream names(text);
        std::string name;
        while(names>>name)if(name=="EGL_MESA_device_software") {
            SDL_SetHint("SDL_HINT_EGL_DEVICE",std::to_string(i).c_str());
            return;
        }
    }
}
}
