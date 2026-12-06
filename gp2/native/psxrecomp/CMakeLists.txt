cmake_minimum_required(VERSION 3.20)
project(WeaponsOfJustice LANGUAGES C CXX)
set(PSXRECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/framework")
set(PSX_SDL_BACKEND SDL2 CACHE STRING "Installed SDL")
set(PSX_RECOMP_UI OFF CACHE BOOL "Use the original game menus")
set(PSX_NETPLAY OFF CACHE BOOL "Single-player game")
set(PSX_ENABLE_VULKAN OFF CACHE BOOL "Software renderer baseline")
set(PSX_DEBUG_TOOLS OFF CACHE BOOL "Disable the network debug server")
set(PSX_SHELLWIN_INTERP ON CACHE BOOL "PAL BIOS shell has partial static coverage")
set(PSXRECOMP_BIOS_STEMS SCPH5552 CACHE STRING "PAL firmware")
set(PSXRECOMP_BIOS_STEM SCPH5552 CACHE STRING "PAL firmware")
include("${PSXRECOMP_ROOT}/runtime/runtime.cmake")
psxrecomp_add_game_runtime(woj-psx
    EXE_NAME "woj-psx"
    WINDOW_TITLE "G-Police: Weapons of Justice"
    MAX_PLAYERS 2
    GEN_MARKER "generated/SCES_016.25_dispatch.c"
    GEN_FULL_GLOB "generated/SCES_016.25_full_*.c"
)
# The emitter produces large C translation units. This keeps the local build
# practical and preserves the code-generation settings used in the flight check.
file(GLOB emitted "${CMAKE_CURRENT_SOURCE_DIR}/generated/*.c" "${PSXRECOMP_ROOT}/generated/*.c")
set_source_files_properties(${emitted} PROPERTIES COMPILE_OPTIONS "-O0")
