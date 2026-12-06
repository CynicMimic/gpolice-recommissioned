# A separate build directory is required. On a 32-bit distribution ordinary
# native builds work too; on x86-64 install the compiler's multilib and i386
# SDL2/OpenGL development packages. No host-native instruction selection.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR i686)
set(CMAKE_C_FLAGS_INIT "-m32 -march=pentium-m -mtune=generic -mfpmath=sse")
set(CMAKE_CXX_FLAGS_INIT "-m32 -march=pentium-m -mtune=generic -mfpmath=sse")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-m32")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-m32")
# Prevent a 64-bit SDL config from winning on Debian multiarch hosts.
if(EXISTS "/usr/lib/i386-linux-gnu/cmake/SDL2/sdl2-config.cmake")
  set(SDL2_DIR "/usr/lib/i386-linux-gnu/cmake/SDL2" CACHE PATH "32-bit SDL2")
endif()
# The offline i686 kit provides the zlib runtime alongside the shared headers.
if(EXISTS "/usr/lib/i386-linux-gnu/libz.so.1")
  set(ZLIB_LIBRARY_RELEASE "/usr/lib/i386-linux-gnu/libz.so.1" CACHE FILEPATH "32-bit zlib")
endif()
