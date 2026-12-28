cmake_minimum_required(VERSION 3.20)
project(gpolice_native DESCRIPTION "G-Police: Recommissioned native port" LANGUAGES C CXX)
# G-Police builds from gp1/ and the top-level shared/ folder alone; it needs
# nothing from Weapons of Justice's gp2/ (test standalone-gp1-tree).
include("${CMAKE_CURRENT_SOURCE_DIR}/../shared/shared.cmake")
# Also support CMake-only rebuilds of existing contributor workspaces.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  scripts/prepare_hd_packs.py assets/hud/GPoliceHUD.bin.gz assets/fonts/GPoliceMenuFonts.bin.gz)
execute_process(COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/scripts/prepare_hd_packs.py"
  COMMAND_ERROR_IS_FATAL ANY)
embed_settings_face("${CMAKE_CURRENT_SOURCE_DIR}/src/SettingsTitles.bin"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/settings_title_data.h.in" settings_title_data.h)
set_property(SOURCE src/graphics_menu.c tests/graphics_menu_input.c APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/settings")
set(CMAKE_C_STANDARD 11)
# The surface marks (src/render/surface_marks.cpp) are C++. Their rules are
# shared with Weapons of Justice: src/render/surface_marks.hpp includes
# shared/mark_patterns.hpp. No exceptions are thrown across the C interface.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(PCRECOMP "${CMAKE_CURRENT_SOURCE_DIR}/third_party/pcrecomp" CACHE PATH "Pinned pcrecomp checkout")
file(GLOB HLE CONFIGURE_DEPENDS "${PCRECOMP}/runtime/win32hle/*.c")
list(FILTER HLE EXCLUDE REGEX "_selftest\\.c$")
# Read-only play cursor access, keeping the pinned mixer unchanged.
list(REMOVE_ITEM HLE "${PCRECOMP}/runtime/win32hle/dsound.c")
list(APPEND HLE src/dsound_clock.c)
file(GLOB LIFT CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_*.c")
# Native callbacks and dispatch own the global register ABI. Only the
# numbered lifted translation units have entry locals and exit write-backs.
file(GLOB LIFTED_BODIES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_0*.c")
# Keep the prepared lift immutable. Redirect only the force checks and the four
# effect-only random draws in private copies, retaining the original register ABI.
set(force_dir "${CMAKE_CURRENT_BINARY_DIR}/force")
foreach(unit 0014 0039 0040 0043 0044 0045 0049 0053 0054 0064 0065 0083 0084 callbacks)
  set(original "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_${unit}.c")
  set(copy "${force_dir}/recomp_${unit}.c")
  list(APPEND force_inputs "${original}")
  list(APPEND force_copies "${copy}")
  list(REMOVE_ITEM LIFT "${original}")
  list(APPEND LIFT "${copy}")
  if(NOT unit STREQUAL "callbacks")
    list(REMOVE_ITEM LIFTED_BODIES "${original}")
    list(APPEND LIFTED_BODIES "${copy}")
  endif()
endforeach()
add_custom_command(OUTPUT ${force_copies}
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/scripts/force_gates.py" "${force_dir}" ${force_inputs}
  DEPENDS scripts/force_gates.py ${force_inputs} VERBATIM)
set_property(SOURCE ${force_copies} APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/generated")
set_property(SOURCE ${LIFTED_BODIES} APPEND PROPERTY COMPILE_DEFINITIONS RECOMP_LOCAL_REGS)
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  set_property(SOURCE ${LIFTED_BODIES} APPEND PROPERTY COMPILE_DEFINITIONS RECOMP_FLAT_MEMORY)
endif()
find_package(ZLIB REQUIRED)
add_library(hle STATIC ${HLE} src/demo_film.c)
target_compile_definitions(hle PUBLIC RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1)
target_include_directories(hle PUBLIC "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32"
  "/usr/include/SDL2")
target_compile_options(hle PRIVATE -Wno-incompatible-pointer-types)
target_link_libraries(hle PUBLIC ZLIB::ZLIB -l:libSDL2-2.0.so.0 -l:libSDL2_ttf-2.0.so.0 pthread m)
add_executable(gpolice-native
  src/app_icon.c src/model_oracle.c src/native_transform.c src/native_faces.c
  src/gameplay_menu.c src/control_menu.c src/graphics_settings.c src/graphics_menu.c
  src/render/native_haze.c src/render/resident_world.c src/render/resident_world_draw.c
  src/render/surface_lamps.c src/ship_collisions.c src/attract_log.c src/main.c
  src/projection.c src/mouse_menu.c src/config_store.c src/world_options.c
  src/keyboard_config.c src/diagnostics.c src/config.c src/presentation_packs.c
  src/camera_tools.c src/crash.c src/snapshot.c src/compat.c src/music.c
  src/dinput.c src/force_feedback.c src/stick_force.c src/bindings.c src/movie_kernel.c src/controls.c
  src/controller_weapons.c src/controls_strafe.c src/bench_input.c
  ${LIFT})
# Observe light selection and clip interpolation at the lifted call
# boundaries. Leave the generated OEM sources and register ABI untouched.
target_link_options(gpolice-native PRIVATE
  "LINKER:--wrap=sub_004BEE54" "LINKER:--wrap=sub_004C0ED8" "LINKER:--wrap=sub_00491EF0"
  "LINKER:--wrap=sub_0048C264" "LINKER:--wrap=sub_004C2EA4")
# Native i386 Linux can place a PIE at the fixed address of the OEM image.
# Give the host executable a separate range in the flat 32-bit address space.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 4 AND
   CMAKE_SYSTEM_PROCESSOR MATCHES "^(i[3-6]86|x86|x86_64|amd64|AMD64)$")
  target_link_options(gpolice-native PRIVATE -no-pie "LINKER:-Ttext-segment=0x08048000")
endif()
add_library(native-render STATIC src/crash_context.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c src/render/engine_geometry.c
  src/render/engine_sprite.c src/render/engine_tinted_sprite.c src/render/engine_texture.c src/render/engine_bridge.c
  src/render/oem_resources.c src/render/oem_runtime.c src/render/native_session.c
  src/render/engine_lines.c src/render/engine_line_variants.c src/render/engine_polygon_variants.c
  src/render/engine_aux_primitives.c src/render/engine_quad_family.c src/render/engine_scaled_entry.c src/render/engine_aux_triangle.c
  src/render/engine_general_polygon.c src/render/engine_general_polygon_entry.c
  src/render/shadows/project.c src/render/shadows/mask.c src/render/shadows/receiver-mesh.c
  src/render/shadows/native_shadow_mesh.c src/render/shadows/native_shadow_project.c
  src/render/shadows/native_shadow_collision.c src/render/shadows/native_shadow_live.c src/render/shadows/native_shadow_casters.c src/render/weapon_fx.c
  src/render/surface_marks.cpp
  src/render/shadows/vehicle_shadows.c src/render/shadows/vehicle_sources.c src/render/shadows/cockpit_shadows.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c
  src/render/engine_material_state.c src/render/engine_material_resolve.c
  src/render/engine_material_scene.c src/render/engine_material_initial.c
  src/render/engine_material_mode.c src/render/engine_live_material.c src/render/engine_registration_owner.c
  src/render/engine_texture_registration.c src/render/engine_texture_slot.c
  src/render/engine_ui_material.c src/render/engine_scaled_material.c
  src/render/engine_textured_material.c src/render/engine_textured_variants.c
  src/render/hud_text.c src/render/map_text.c src/render/frontend_art.c
  src/render/frontend_background.c src/render/movie_frame.c src/render/fps_overlay.c src/render/bitmap_text.c src/render/engine_rect.c)
target_include_directories(native-render PUBLIC src/render)
target_link_libraries(native-render PUBLIC hle -l:libGL.so.1)
target_link_libraries(gpolice-native PRIVATE native-render hle)
target_sources(gpolice-native PRIVATE src/cockpit_extension.c src/loadout_spin.c src/debug_tools.c src/debug_tools_draw.c src/demo_tools.c src/demo_bar.c)
target_sources(gpolice-native PRIVATE src/resource_overrides.c src/resource_overrides_runtime.c)
target_sources(gpolice-native PRIVATE src/audio_remaster.c src/sound_menu.c)
target_sources(gpolice-native PRIVATE "${GP_SHARED_DIR}/subtitle_s1.cpp")
set_property(SOURCE "${GP_SHARED_DIR}/subtitle_s1.cpp" APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/settings")
target_sources(gpolice-native PRIVATE src/subtitle_pc.c)
target_link_options(gpolice-native PRIVATE "LINKER:--wrap=hle_com_vtable"
  "LINKER:--wrap=sub_004D8780" "LINKER:--wrap=sub_004EA298")
target_link_libraries(gpolice-native PRIVATE -l:libGL.so.1)
target_compile_definitions(gpolice-native PRIVATE _GNU_SOURCE)
target_compile_options(gpolice-native PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_funcs.h -Wno-overflow -Wno-unused-label)
add_executable(hle-host-test "${PCRECOMP}/runtime/win32hle/host_selftest.c")
target_link_libraries(hle-host-test PRIVATE hle)
enable_testing()
# Source groups that several test programs compile (sources stay in this order).
set(GP_RENDERER_SOURCES src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
set(GP_SHADOW_CORE_SOURCES src/render/shadows/project.c src/render/shadows/mask.c src/render/shadows/receiver-mesh.c
  src/render/shadows/native_shadow_mesh.c src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c)
set(GP_PCRECOMP_INCLUDES "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32")
# A test program compiled with assertions on (-UNDEBUG), with its CTest case:
#   gp_test_program(TARGET [TEST NAME [ARGS ...]] [SDL_DUMMY] [MANUAL] SOURCES ...
#                   [INCLUDE ...] [DEFINITIONS ...] [LINK ...])
# Every keyword adds PRIVATE usage; without TEST no case is registered (a
# fixture run by hand or by a script). SDL_DUMMY runs the case with SDL's dummy
# video and audio drivers. MANUAL leaves a fixture that no test or script runs
# out of the default build: build it with --target (docs/TESTING.md lists them).
# Programs that need anything else are written out.
function(gp_test_program target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "SDL_DUMMY;MANUAL" "TEST" "ARGS;SOURCES;INCLUDE;DEFINITIONS;LINK")
  if(arg_MANUAL)
    add_executable(${target} EXCLUDE_FROM_ALL ${arg_SOURCES})
  else()
    add_executable(${target} ${arg_SOURCES})
  endif()
  if(arg_INCLUDE)
    target_include_directories(${target} PRIVATE ${arg_INCLUDE})
  endif()
  if(arg_DEFINITIONS)
    target_compile_definitions(${target} PRIVATE ${arg_DEFINITIONS})
  endif()
  target_compile_options(${target} PRIVATE -UNDEBUG)
  if(arg_LINK)
    target_link_libraries(${target} PRIVATE ${arg_LINK})
  endif()
  # The compatibility fullscreen pass also runs in standalone renderer fixtures.
  if("src/render/native_render.c" IN_LIST arg_SOURCES)
    target_link_libraries(${target} PRIVATE -l:libGL.so.1)
  endif()
  if(arg_TEST)
    add_test(NAME ${arg_TEST} COMMAND ${target} ${arg_ARGS})
    if(arg_SDL_DUMMY)
      set_tests_properties(${arg_TEST} PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
    endif()
  endif()
endfunction()
add_executable(bench-pace tests/bench_pace.c)
target_compile_options(bench-pace PRIVATE -Wall -Wextra -Werror)
add_test(NAME bench-pace COMMAND bench-pace)
set_tests_properties(bench-pace PROPERTIES TIMEOUT 5)
# Manual real-clock probe. Wall time depends on the host scheduler.
add_executable(bench-pace-sdl EXCLUDE_FROM_ALL tests/bench_pace_sdl.c)
target_link_libraries(bench-pace-sdl PRIVATE hle)
gp_test_program(crt-presentation-test TEST crt-presentation-timing-geometry SOURCES tests/crt_presentation.c INCLUDE src/render LINK m)
gp_test_program(crt-pixels-test SOURCES tests/crt_pixels.c LINK native-render)
add_test(NAME crt-shader-embed COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_crt_shaders.py" --check)
add_test(NAME crt-monitor-assets COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_monitor_pack.py" --check)
add_test(NAME optional-resource-overrides COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/.venv/bin/python" "${CMAKE_CURRENT_SOURCE_DIR}/tests/resource_overrides.py")
add_test(NAME hle-host COMMAND hle-host-test)
set_tests_properties(hle-host PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
gp_test_program(registry-test TEST registry-enumeration SOURCES tests/registry.c LINK hle)
gp_test_program(input-test TEST input-events SDL_DUMMY SOURCES tests/input.c src/dinput.c src/force_feedback.c src/stick_force.c src/bindings.c src/config.c LINK hle)
set(force_fixture "${force_dir}/original_test.c")
add_custom_command(OUTPUT "${force_fixture}"
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/force_original.py"
    "${force_fixture}" "${force_dir}" "${CMAKE_CURRENT_SOURCE_DIR}/generated"
  DEPENDS tests/force_original.py ${force_copies} generated/recomp_0135.c VERBATIM)
set_property(SOURCE "${force_fixture}" APPEND PROPERTY COMPILE_DEFINITIONS RECOMP_LOCAL_REGS)
gp_test_program(force-test TEST native-stick-forces SDL_DUMMY
  SOURCES tests/force_feedback.c "${force_fixture}" src/dinput.c src/force_feedback.c src/stick_force.c
    src/bindings.c src/config.c INCLUDE src generated LINK hle)
target_link_options(force-test PRIVATE "LINKER:--wrap=open" "LINKER:--wrap=close" "LINKER:--wrap=ioctl"
  "LINKER:--wrap=write" "LINKER:--wrap=SDL_JoystickPath")
gp_test_program(dialog-test TEST dialog-paint-input SDL_DUMMY SOURCES tests/dialog.c LINK hle)
add_executable(path-test "${PCRECOMP}/runtime/win32hle/hle_path_selftest.c")
target_link_libraries(path-test PRIVATE hle)
add_test(NAME private-path-overlay COMMAND path-test)
gp_test_program(save-overlay-test TEST original-file-preservation SOURCES tests/save_overlay.c LINK hle)
gp_test_program(strict-dispatch-test TEST strict-missing-target SOURCES tests/strict_dispatch.c INCLUDE "${PCRECOMP}/runtime/recomp32"
  DEFINITIONS RECOMP_STRICT_DISPATCH=1)
gp_test_program(x87-environment-test TEST x87-host-environment SOURCES tests/x87_host_environment.c INCLUDE "${PCRECOMP}/runtime/recomp32"
  DEFINITIONS RECOMP_X87_EXTENDED=1 LINK m)
gp_test_program(music-test TEST local-cd-audio SOURCES tests/music.c LINK hle)
set_tests_properties(local-cd-audio PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy" TIMEOUT 10)
gp_test_program(host-events-test TEST threaded-host-events SOURCES tests/host_events.c LINK hle)
add_executable(movie-kernel-test tests/movie_kernel.c src/movie_kernel.c)
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  target_compile_definitions(movie-kernel-test PRIVATE RECOMP_FLAT_MEMORY)
endif()
target_include_directories(movie-kernel-test PRIVATE "${PCRECOMP}/runtime/recomp32")
target_compile_options(movie-kernel-test PRIVATE -UNDEBUG)
add_test(NAME native-movie-transform COMMAND movie-kernel-test)
gp_test_program(dsound-notify-test TEST sound-playback-notifications SDL_DUMMY SOURCES tests/dsound_notify.c LINK hle)

gp_test_program(controls-test TEST imported-mod-controls SDL_DUMMY SOURCES tests/controls.c tests/demo_controls_stubs.c src/camera_tools.c
  src/config.c src/controls.c src/controller_weapons.c src/controls_strafe.c LINK hle)
gp_test_program(strafe-adapter-test TEST native-strafe-adapter SOURCES tests/controls_strafe.c src/controls_strafe.c INCLUDE src
  ${GP_PCRECOMP_INCLUDES} DEFINITIONS RECOMP_X87_EXTENDED=1 LINK m)
foreach(kind motion visual speed)
  add_executable(strafe-${kind}-test tests/controls_strafe_${kind}.c)
  target_include_directories(strafe-${kind}-test PRIVATE src)
  target_compile_options(strafe-${kind}-test PRIVATE -UNDEBUG)
  target_link_libraries(strafe-${kind}-test PRIVATE m)
  add_test(NAME strafe-${kind} COMMAND strafe-${kind}-test)
endforeach()
target_sources(strafe-visual-test PRIVATE tests/controls_strafe_visual_reference.c)

add_executable(crash-report-harness tests/crash_harness.c src/crash.c src/crash_context.c)
target_include_directories(crash-report-harness PRIVATE src "${PCRECOMP}/runtime/recomp32")
target_compile_definitions(crash-report-harness PRIVATE RECOMP_STRICT_DISPATCH=1)
target_link_libraries(crash-report-harness PRIVATE pthread)
add_test(NAME bench-pace-runner COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/bench_pace_runner.py")
set_tests_properties(bench-pace-runner PROPERTIES TIMEOUT 10)
add_test(NAME crash-reporting COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/crash_reporting.py" --harness $<TARGET_FILE:crash-report-harness> --temporary-output)
# G-Police must build without Weapons of Justice (ROADMAP.md#shared-code-20261216):
# configure a copy of gp1/ and shared/ with no gp2/, and fail if the build
# names gp2/ (docs/TESTING.md#standalone-tree).
add_test(NAME standalone-gp1-tree COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/standalone_tree.py"
  --cmake "${CMAKE_COMMAND}" --generator "${CMAKE_GENERATOR}" --pcrecomp "${PCRECOMP}"
  --c-compiler "${CMAKE_C_COMPILER}" --cxx-compiler "${CMAKE_CXX_COMPILER}" --toolchain-file "${CMAKE_TOOLCHAIN_FILE}")
set_tests_properties(standalone-gp1-tree PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
# Both games embed SMAA.hlsl from shared/ (docs/NATIVE-SMAA.md).
add_test(NAME smaa-shader-embed COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/../shared/embed-smaa.py" --check)
# The Linux installer's source, destination and save-protection rules
# (packaging/linux_install.py, install-linux.sh.in); temporary folders only.
add_test(NAME packaging-installer COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/packaging/test_installer.py")
set_tests_properties(packaging-installer PROPERTIES TIMEOUT 60)

gp_test_program(config-test TEST native-configuration ARGS "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceNative.ini" SOURCES tests/config.c
  src/config.c INCLUDE src)
add_test(NAME launcher-configuration COMMAND "${Python3_EXECUTABLE}" -B
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/launcher_config.py" --binary $<TARGET_FILE:gpolice-native>)
add_test(NAME campaign-resource-boundaries COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/audit_campaign.py")

gp_test_program(camera-tools-state-test TEST native-camera-state SOURCES tests/camera_tools_state.c INCLUDE src LINK m)
gp_test_program(camera-tools-adapter-test TEST native-camera-adapter SDL_DUMMY SOURCES tests/camera_tools.c src/camera_tools.c INCLUDE src LINK hle)
add_test(NAME native-camera-source-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_camera_tools_integration.py")

gp_test_program(keyboard-config-test TEST native-keyboard-settings SDL_DUMMY SOURCES tests/keyboard_config.c src/keyboard_config.c
  src/config.c INCLUDE src LINK hle)
add_test(NAME native-keyboard-source-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/keyboard_config_integration.py")

gp_test_program(world-options-test TEST native-world-options SOURCES tests/world_options.c src/world_options.c INCLUDE src
  ${GP_PCRECOMP_INCLUDES} DEFINITIONS RECOMP_X87_EXTENDED=1 LINK m)
add_test(NAME native-settings-migration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/import_mod_settings.py")
gp_test_program(checked-memory-test TEST checked-native-resource-reads SOURCES tests/checked_memory.c LINK hle)

gp_test_program(config-store-test TEST native-settings-persistence SOURCES tests/config_store.c src/config.c src/config_store.c INCLUDE src)
gp_test_program(mouse-menu-test TEST native-mouse-menu SDL_DUMMY SOURCES tests/mouse_menu.c src/mouse_menu.c src/config.c src/config_store.c
  INCLUDE src LINK hle)
add_test(NAME native-mouse-menu-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/mouse_menu_integration.py")
# The Python interpreter may be 64-bit even for the i686 build.
math(EXPR MOUSE_TEST_BITS "8 * ${CMAKE_SIZEOF_VOID_P}")
add_test(NAME native-mouse-original-hit-testing COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/mouse_menu_hit_original.py"
  --cc "${CMAKE_C_COMPILER}" --bits ${MOUSE_TEST_BITS})
add_test(NAME native-mouse-original-activity COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/mouse_activity_original.py")

gp_test_program(projection-test TEST native-projection SOURCES tests/projection.c src/projection.c INCLUDE src ${GP_PCRECOMP_INCLUDES}
  DEFINITIONS RECOMP_X87_EXTENDED=1 LINK m)

# Reject stale or incomplete generated units even on a player-only build.
add_custom_target(check-projection-range
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/scripts/integrate_projection_range.py" --build
  VERBATIM)
add_dependencies(gpolice-native check-projection-range)
add_executable(projection-range-test tests/projection_range.c)
target_include_directories(projection-range-test PRIVATE src)
target_compile_options(projection-range-test PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME native-projection-range COMMAND projection-range-test)
add_test(NAME native-projection-range-integration
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/projection_range_integration.py")
set_tests_properties(native-projection-range native-projection-range-integration PROPERTIES TIMEOUT 30)

foreach(kind geometry texture oem)
  add_executable(native-render-${kind}-test tests/native_render_${kind}.c)
  target_link_libraries(native-render-${kind}-test PRIVATE native-render)
  target_compile_options(native-render-${kind}-test PRIVATE -UNDEBUG)
  add_test(NAME native-render-${kind} COMMAND native-render-${kind}-test)
endforeach()
gp_test_program(native-render-line-variants-test TEST native-render-line-variants SOURCES tests/native_render_line_variants.c
  src/render/engine_line_variants.c INCLUDE src/render LINK m)
# These pixel fixtures need an owned display; tests/native_render_driver.py
# creates and cleans one explicitly, so ordinary CTest never uses the desktop.
gp_test_program(native-render-pixels-test MANUAL SOURCES tests/native_render.c tests/native_guest_stubs.c LINK native-render)
gp_test_program(native-render-line-pixels-test MANUAL SOURCES tests/native_render_line_pixels.c src/render/engine_line_variants.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-render-session-test MANUAL SOURCES tests/native_render_session.c tests/native_guest_stubs.c LINK native-render)

gp_test_program(frontend-art-test TEST native-frontend-master-art ARGS "${CMAKE_CURRENT_SOURCE_DIR}/assets/menus/GPoliceMenus.bin" SOURCES
  tests/frontend_art.c src/render/frontend_art.c INCLUDE src LINK m)
add_test(NAME preserved-frontend-assets COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/frontend_assets.py")
gp_test_program(frontend-background-test TEST native-frontend-image-resources ARGS
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/menus/GPoliceMenus.bin" SOURCES tests/frontend_background.c src/render/frontend_background.c
  src/render/frontend_art.c src/render/engine_sprite.c INCLUDE src LINK m)
gp_test_program(hud-map-text-test TEST native-hud-map-text SOURCES tests/hud_map_text.c src/render/hud_text.c src/render/map_text.c INCLUDE
  src LINK m)
gp_test_program(hud-coverage-test TEST native-hud-glyph-coverage SOURCES tests/hud_coverage.c INCLUDE src)
add_test(NAME native-presentation-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/presentation_integration.py")

gp_test_program(fps-overlay-test TEST native-fps-overlay SOURCES tests/fps_overlay.c src/render/fps_overlay.c INCLUDE src/render LINK m)
gp_test_program(fps-overlay-pixels-test MANUAL SOURCES tests/fps_overlay_pixels.c src/render/fps_overlay.c ${GP_RENDERER_SOURCES} INCLUDE
  src/render LINK hle)
gp_test_program(native-movie-pixels-test MANUAL SOURCES tests/native_movie_pixels.c src/render/movie_frame.c ${GP_RENDERER_SOURCES} INCLUDE
  src/render LINK hle)
gp_test_program(native-render-rect-test TEST native-render-rectangle SOURCES tests/native_render_rect.c src/render/engine_rect.c INCLUDE
  src/render LINK m)
gp_test_program(native-render-rect-pixels-test MANUAL SOURCES tests/native_render_rect_pixels.c src/render/engine_rect.c ${GP_RENDERER_SOURCES}
  INCLUDE src/render LINK hle)
gp_test_program(native-sprite-storage-test TEST native-sprite-storage SOURCES tests/native_sprite_storage.c src/render/engine_sprite.c
  INCLUDE src/render LINK m)
gp_test_program(native-sprite-storage-pixels-test MANUAL SOURCES tests/native_sprite_storage_pixels.c src/render/engine_sprite.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-tinted-sprite-test TEST native-tinted-sprite SOURCES tests/native_tinted_sprite.c src/render/engine_tinted_sprite.c
  src/render/engine_quad_family.c src/render/engine_bridge.c INCLUDE src/render LINK m)
gp_test_program(native-tinted-sprite-pixels-test MANUAL SOURCES tests/native_tinted_sprite_pixels.c src/render/engine_tinted_sprite.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-polygon-variants-test TEST native-polygon-variants SOURCES tests/native_polygon_variants.c
  src/render/engine_polygon_variants.c INCLUDE src/render tests LINK m)
gp_test_program(native-engine-view-test TEST native-engine-view SOURCES tests/native_engine_view.c src/render/engine_bridge.c
  src/render/engine_geometry.c src/render/engine_sprite.c src/render/engine_tinted_sprite.c src/render/engine_quad_family.c INCLUDE
  src/render LINK m)
gp_test_program(native-render-aux-test TEST native-render-aux SOURCES tests/native_render_aux.c src/render/engine_aux_primitives.c INCLUDE
  src/render LINK m)
gp_test_program(native-quad-family-test TEST native-quad-family SOURCES tests/native_quad_family.c src/render/engine_quad_family.c INCLUDE
  src/render LINK m)
gp_test_program(native-quad-family-adapter-test TEST native-quad-family-adapter SOURCES tests/native_quad_family_adapter.c
  src/render/engine_quad_family.c src/render/engine_bridge.c INCLUDE src/render LINK m)
gp_test_program(native-textured-variants-test TEST native-textured-variants SOURCES tests/native_textured_variants.c
  src/render/engine_textured_variants.c INCLUDE src/render LINK m)
gp_test_program(native-textured-clip-pixels-test TEST native-textured-clip-pixels SOURCES tests/native_textured_clip_pixels.c
  src/render/engine_textured_variants.c src/render/engine_geometry.c src/render/engine_material_resolve.c src/render/engine_live_material.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-material-state-test TEST native-material-state SOURCES tests/native_material_state.c
  src/render/engine_material_state.c INCLUDE src/render)
gp_test_program(native-material-state-ui-test TEST native-material-state-ui SOURCES tests/native_material_state_ui.c
  src/render/engine_material_state.c src/render/engine_ui_material.c INCLUDE src/render)
gp_test_program(native-material-scene-test TEST native-material-scene SOURCES tests/native_material_scene.c
  src/render/engine_material_scene.c INCLUDE src/render)
gp_test_program(native-material-initial-test TEST native-material-initial SOURCES tests/native_material_initial.c
  src/render/engine_material_initial.c INCLUDE src/render)
gp_test_program(native-material-mode-test TEST native-material-mode SOURCES tests/native_material_mode.c src/render/engine_material_mode.c
  INCLUDE src/render)
gp_test_program(native-texture-registration-test TEST native-texture-registration SOURCES tests/native_texture_registration.c
  src/render/engine_texture_registration.c INCLUDE src/render)
gp_test_program(native-texture-slot-test TEST native-texture-slot SOURCES tests/native_texture_slot.c src/render/engine_texture_slot.c
  INCLUDE src/render)
gp_test_program(native-textured-material-test TEST native-textured-material SOURCES tests/native_textured_material.c
  src/render/engine_textured_material.c INCLUDE src/render)
gp_test_program(native-ui-material-test TEST native-ui-material SOURCES tests/native_ui_material.c src/render/engine_ui_material.c INCLUDE src/render)
gp_test_program(native-material-resolve-test TEST native-material-resolve SOURCES tests/native_material_resolve.c
  src/render/engine_material_resolve.c INCLUDE src/render)
gp_test_program(native-scaled-material-test TEST native-scaled-material SOURCES tests/native_scaled_material.c
  src/render/engine_scaled_material.c INCLUDE src/render)
gp_test_program(native-quad-family-pixels-test MANUAL SOURCES tests/native_quad_family_pixels.c src/render/engine_quad_family.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-render-aux-pixels-test MANUAL SOURCES tests/native_render_aux_pixels.c src/render/engine_aux_primitives.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-render-material-pixels-test MANUAL SOURCES tests/native_render_material_pixels.c ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-effect-key-pixels-test TEST native-effect-key-pixels SOURCES tests/native_effect_key_pixels.c
  src/render/engine_texture.c src/render/engine_material_resolve.c ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-batch-pixels-test TEST native-batch-pixels SOURCES tests/native_batch_pixels.c ${GP_RENDERER_SOURCES} INCLUDE
  src/render LINK hle)
gp_test_program(native-polygon-pixels-test TEST native-polygon-pixels SOURCES tests/native_polygon_pixels.c
  src/render/engine_polygon_variants.c ${GP_RENDERER_SOURCES} INCLUDE src/render tests LINK hle)
# Geometry-only adapters explicitly leave session material ownership unbound.
foreach(t native-render-line-variants-test native-render-line-pixels-test
    native-render-rect-test native-render-rect-pixels-test native-polygon-variants-test
    native-render-aux-test native-render-aux-pixels-test native-polygon-pixels-test)
  target_sources(${t} PRIVATE tests/native_live_material_stubs.c src/render/engine_material_state.c)
endforeach()
foreach(t native-tinted-sprite-test native-engine-view-test native-quad-family-adapter-test)
  target_sources(${t} PRIVATE tests/native_live_material_stubs.c tests/native_session_stubs.c
    src/render/engine_material_state.c src/render/engine_ui_material.c
    src/render/engine_textured_material.c src/render/engine_textured_variants.c)
endforeach()
gp_test_program(native-material-owner-test TEST native-material-owner SOURCES tests/native_material_owner.c
  src/render/engine_material_state.c src/render/engine_material_initial.c src/render/engine_material_scene.c INCLUDE src/render)
gp_test_program(native-material-commit-test TEST native-material-commit SOURCES tests/native_material_commit.c
  src/render/engine_live_material.c INCLUDE src/render)
gp_test_program(native-registration-owner-test TEST native-registration-owner SOURCES tests/native_registration_owner.c
  src/render/engine_registration_owner.c src/render/engine_texture_registration.c src/render/engine_texture_slot.c INCLUDE src/render)

gp_test_program(native-scaled-entry-test TEST native-scaled-entry SOURCES tests/native_scaled_entry.c src/render/engine_scaled_entry.c
  src/render/engine_quad_family.c src/render/engine_scaled_material.c INCLUDE src/render LINK m)
gp_test_program(loadout-spin-test TEST loadout-spin SOURCES tests/loadout_spin.c src/loadout_spin.c INCLUDE src)
gp_test_program(native-smaa-test TEST native-smaa-pixels SOURCES tests/native_smaa.c src/render/native_smaa.c LINK hle GL)
set_tests_properties(native-smaa-pixels PROPERTIES SKIP_RETURN_CODE 77)
gp_test_program(native-smaa-renderer-test TEST native-smaa-renderer SOURCES tests/native_smaa_renderer.c LINK native-render)
set_tests_properties(native-smaa-renderer PROPERTIES SKIP_RETURN_CODE 77)
gp_test_program(native-aspect-test TEST native-aspect-viewport SOURCES tests/native_aspect.c LINK native-render)
gp_test_program(native-aspect-pixels-test TEST native-aspect-pixels SOURCES tests/native_aspect_pixels.c LINK native-render)
set_tests_properties(native-aspect-pixels PROPERTIES SKIP_RETURN_CODE 77)

gp_test_program(native-aux-triangle-test TEST native-aux-triangle SOURCES tests/native_aux_triangle.c src/render/engine_aux_triangle.c
  src/render/engine_material_state.c INCLUDE src/render)
gp_test_program(native-texture-stage-test TEST native-texture-stage SOURCES tests/native_texture_stage.c src/render/engine_texture.c INCLUDE
  src/render)
gp_test_program(texture-name-pool-test TEST texture-name-pool SOURCES tests/texture_name_pool.c INCLUDE src/render)
gp_test_program(native-texture-capacity-test TEST native-texture-capacity SOURCES tests/native_texture_capacity.c
  src/render/engine_texture.c INCLUDE src/render)
gp_test_program(native-general-polygon-test TEST native-general-polygon SOURCES tests/native_general_polygon.c
  src/render/engine_general_polygon.c src/render/engine_general_polygon_entry.c src/render/engine_material_state.c INCLUDE src/render LINK m)
gp_test_program(native-shadow-mesh-test TEST native-shadow-mesh SOURCES tests/native_shadow_mesh.c ${GP_SHADOW_CORE_SOURCES} INCLUDE
  src/render src/render/shadows LINK m pthread)
gp_test_program(native-shadow-project-test TEST native-shadow-project SOURCES tests/native_shadow_project.c ${GP_SHADOW_CORE_SOURCES}
  src/render/shadows/native_shadow_project.c INCLUDE src/render src/render/shadows LINK m pthread)
gp_test_program(native-shadow-pixels-test MANUAL SOURCES tests/native_shadow_pixels.c ${GP_SHADOW_CORE_SOURCES}
  src/render/shadows/native_shadow_project.c ${GP_RENDERER_SOURCES} src/render/engine_live_material.c src/render/engine_material_state.c
  src/render/engine_material_resolve.c INCLUDE src/render src/render/shadows LINK hle)
gp_test_program(native-shadow-collision-test TEST native-shadow-collision SOURCES tests/native_shadow_collision.c
  src/render/shadows/native_shadow_collision.c INCLUDE src/render src/render/shadows LINK hle)
gp_test_program(native-shadow-live-test TEST native-shadow-live SOURCES tests/native_shadow_live.c src/render/shadows/native_shadow_live.c
  src/render/shadows/native_shadow_casters.c src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c
  src/render/shadows/vehicle_shadows.c src/render/shadows/vehicle_sources.c src/render/shadows/cockpit_shadows.c INCLUDE src/render
  src/render/shadows LINK hle)
# Remastered weapon fire (docs/WEAPON-EFFECTS.md): generated tables and replacement rules.
gp_test_program(weapon-fx-test TEST weapon-fx SOURCES tests/weapon_fx.c tests/surface_marks_stub.c src/render/weapon_fx.c INCLUDE src/render
  LINK hle m)
# Bullet holes and burn marks (docs/WEAPON-EFFECTS.md#marks): laying and
# grouping on synthetic faces, the draws through a stand-in renderer, and the
# shared rules against the sequel's reference masks when they are present.
add_executable(surface-marks-test tests/surface_marks.cpp src/render/surface_marks.cpp)
target_include_directories(surface-marks-test PRIVATE src/render)
target_compile_options(surface-marks-test PRIVATE -UNDEBUG -Wall -Wextra)
add_test(NAME surface-marks COMMAND surface-marks-test
  --golden "${CMAKE_CURRENT_SOURCE_DIR}/../shared/marks-golden.txt")
add_test(NAME native-shadow-source-integration COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_shadow_integration.py")
add_test(NAME lifted-native-register-handoffs COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/integrate_register_handoffs.py" --check)
add_test(NAME verified-oem-callback-integration COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/.venv/bin/python"
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/callback_integration.py")

gp_test_program(native-frontend-cache-test TEST native-frontend-cache SOURCES tests/native_frontend_cache.c src/render/frontend_cache.c
  INCLUDE src/render)
gp_test_program(native-frontend-cache-pixels-test MANUAL SOURCES tests/native_frontend_cache_pixels.c LINK native-render)

gp_test_program(native-depth-layers-test TEST native-depth-layers SOURCES tests/native_depth_layers.c src/render/engine_polygon_variants.c
  src/render/engine_live_material.c src/render/engine_material_state.c src/render/engine_material_resolve.c INCLUDE src/render LINK hle)

gp_test_program(native-shadow-surfaces-test TEST native-shadow-surfaces SOURCES tests/native_shadow_surfaces.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c INCLUDE src/render LINK m pthread)

gp_test_program(native-shadow-silhouette-test TEST native-shadow-silhouette SOURCES tests/native_shadow_silhouette.c
  src/render/shadows/silhouette.c INCLUDE src/render LINK m)
gp_test_program(vehicle-shadows-test TEST vehicle-shadows SOURCES tests/vehicle_shadows.c src/render/shadows/vehicle_shadows.c
  src/render/shadows/native_shadow_mesh.c src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c
  src/render/shadows/mask.c src/render/shadows/project.c src/render/shadows/receiver-mesh.c INCLUDE src/render LINK m pthread)
gp_test_program(shadow-optimization-test TEST shadow-optimization SOURCES tests/shadow_optimization.c tests/shadow_frame_replay.c
  tests/reference/vehicle_before_opt.c src/render/shadows/vehicle_shadows.c tests/reference/shadow_surfaces_before_opt.c
  tests/reference/shadow_silhouette_before_opt.c src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c INCLUDE
  src/render src/render/shadows LINK m pthread)

gp_test_program(shadow-casters-test TEST shadow-casters SOURCES tests/shadow_casters.c src/render/shadows/native_shadow_casters.c
  src/render/shadows/vehicle_sources.c INCLUDE src/render)
# Traffic-density lookup indexes (9 December 2026): indexed against linear scans,
# then again with GP_CASTER_INDEX=0, where both sides scan.
gp_test_program(shadow-indexes-test TEST shadow-indexes SOURCES tests/shadow_indexes.c src/render/shadows/native_shadow_mesh.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c src/render/shadows/mask.c src/render/shadows/project.c
  src/render/shadows/receiver-mesh.c INCLUDE src/render LINK m pthread)
add_test(NAME shadow-indexes-linear COMMAND shadow-indexes-test)
set_tests_properties(shadow-indexes-linear PROPERTIES ENVIRONMENT "GP_CASTER_INDEX=0")

gp_test_program(shadow-receivers-test TEST shadow-receivers SOURCES tests/shadow_receivers.c src/render/shadows/native_shadow_surfaces.c
  src/render/shadows/silhouette.c INCLUDE src/render LINK m pthread)

gp_test_program(native-shadow-stencil-test SOURCES tests/native_shadow_stencil.c INCLUDE src/render LINK native-render)
# GPU fixture (docs/SHADOWS.md#cockpit-shadows); run with a display, optionally
# GP_TEST_LEGACY=1 or GP_TEST_LEGACY=nostencil and an MSAA sample count.
gp_test_program(cockpit-shadows-test SOURCES tests/cockpit_shadows.c INCLUDE src/render LINK native-render m)
gp_test_program(shadow-gpu-benchmark SOURCES tests/shadow_gpu_benchmark.c INCLUDE src/render LINK native-render)
gp_test_program(shadow-batch-compare SOURCES tests/shadow_batch_compare.c INCLUDE src/render DEFINITIONS GP_SHADOW_BATCH_INFO=1 LINK native-render m)

# Owned-display smoke compositing and GPU timing fixture; no desktop launch.
gp_test_program(native-smoke-pixels-test SOURCES tests/native_smoke_pixels.c INCLUDE src/render LINK native-render)

add_executable(debug-tools-test tests/debug_tools.c tests/demo_ui_stubs.c src/debug_tools.c)
target_include_directories(debug-tools-test PRIVATE src)
target_link_libraries(debug-tools-test PRIVATE hle)
target_compile_options(debug-tools-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
add_test(NAME native-debug-tools COMMAND debug-tools-test)
set_tests_properties(native-debug-tools PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_test(NAME native-debug-tools-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/debug_tools_integration.py")

add_test(NAME native-campaign-selection-original COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/campaign_selection_original.py")

gp_test_program(demo-film-test TEST native-demo-film SOURCES tests/demo_film.c INCLUDE src LINK hle)
set_tests_properties(native-demo-film PROPERTIES TIMEOUT 10)
add_executable(demo-tools-test tests/demo_tools.c src/demo_tools.c)
target_include_directories(demo-tools-test PRIVATE src)
target_link_libraries(demo-tools-test PRIVATE hle)
target_compile_options(demo-tools-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
add_test(NAME native-demo-tools COMMAND demo-tools-test)
set_tests_properties(native-demo-tools PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_test(NAME native-demo-tools-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/demo_tools_integration.py")

add_test(NAME native-timestop-source-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_timestop_integration.py")

add_executable(demo-bar-test tests/demo_bar.c src/demo_bar.c)
target_include_directories(demo-bar-test PRIVATE src)
target_link_libraries(demo-bar-test PRIVATE m)
target_compile_options(demo-bar-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
add_test(NAME native-demo-bar COMMAND demo-bar-test)

# Marked cockpit completions and ordinary/pause rendering consistency.
gp_test_program(cockpit-extension-test TEST cockpit-extension-geometry SOURCES tests/cockpit_extension.c src/cockpit_extension.c INCLUDE src
  ${GP_PCRECOMP_INCLUDES} LINK m)
add_test(NAME cockpit-extension-data COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_cockpit_data.py" --check)

gp_test_program(ship-collisions-test TEST civilian-ship-collisions ARGS "${CMAKE_CURRENT_SOURCE_DIR}/local/original-v2.gpn" SOURCES
  tests/ship_collisions.c src/ship_collisions.c INCLUDE src ${GP_PCRECOMP_INCLUDES} DEFINITIONS RECOMP_X87_EXTENDED=1)
add_test(NAME civilian-ship-original-branches COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ship_collisions_original.py")

gp_test_program(billboard-texture-test TEST billboard-texture SOURCES tests/billboard_texture.c src/render/engine_texture.c INCLUDE src/render LINK m)


gp_test_program(menu-fonts-test SOURCES tests/menu_fonts.c INCLUDE src/render)
# The packs are optional here (the tests are disabled below when a pack is absent); name them
# from the source folder so any build folder works (17 December 2026).
add_test(NAME menu-fonts-pack COMMAND menu-fonts-test "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/GPoliceMenuFonts.bin")

gp_test_program(hud-art-test TEST hud-phosphor-art ARGS "${CMAKE_CURRENT_SOURCE_DIR}/assets/hud/GPoliceHUD.bin" SOURCES tests/hud_art.c
  INCLUDE src/render LINK m)
gp_test_program(hud-pixels-test SOURCES tests/hud_pixels.c INCLUDE src/render LINK native-render)

# Private GPU fixture; run through check_bloom_gpu.py on an owned display.
gp_test_program(flight-shutter-pixels-test SOURCES tests/flight_shutter_pixels.c LINK native-render)
gp_test_program(bloom-pixels-test SOURCES tests/bloom_pixels.c INCLUDE src/render LINK native-render)

gp_test_program(bloom-catalog-test TEST selective-bloom-catalog SOURCES tests/bloom_catalog.c INCLUDE src/render LINK m)
add_test(NAME native-bloom-gamma-catalog-integrity COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/bloom_gamma_integrity.py")
# Surface shading, stage 0 (docs/SURFACE-SHADING.md#tests): the shared header in C and C++, the
# generated class table, and the catalogue against the disc (skipped without it).
gp_test_program(surface-classes-test TEST native-surface-classes SOURCES tests/surface_classes.c tests/surface_shading_cxx.cpp
  INCLUDE src/render)
add_test(NAME native-surface-catalog COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/scripts/catalog_surfaces.py" --check)
set_tests_properties(native-surface-catalog PROPERTIES SKIP_RETURN_CODE 77)
# Surface shading, stage 1 (docs/SURFACE-SHADING.md#tests): the map light's rules (the centre and
# origin tests, shared corners, the soft top three, clip interpolation).
gp_test_program(surface-lamps-test TEST native-surface-lamps SOURCES tests/surface_lamps.c INCLUDE src/render LINK m)

gp_test_program(native-haze-test TEST native-haze-model-scene SOURCES tests/native_haze.c src/render/native_haze.c INCLUDE src/render LINK m)
gp_test_program(haze-pixels-test TEST native-haze-pixels SOURCES tests/haze_pixels.c ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
# The dome lattice's reveal and pulse, over packets and fans alike.
gp_test_program(dome-lattice-pixels-test TEST native-dome-lattice-pixels SOURCES tests/dome_lattice_pixels.c ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)

add_test(NAME native-haze-source-integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/native_haze_integration.py)
add_test(NAME native-graphics-capabilities-original COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/.venv/bin/python" "${CMAKE_CURRENT_SOURCE_DIR}/tests/graphics_capabilities_original.py")

gp_test_program(haze-benchmark SOURCES tests/haze_benchmark.c ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)

gp_test_program(graphics-settings-test TEST native-graphics-settings SOURCES tests/graphics_settings.c src/graphics_settings.c src/config.c
  src/config_store.c INCLUDE src)
# HD presentation defaults, pack check, grey-out and fallback (docs/GRAPHICS-MENU.md#hd-presentation).
gp_test_program(hd-presentation-test TEST native-hd-presentation
  ARGS "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceNative.ini" "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceLegacy.ini"
  SOURCES tests/hd_presentation.c src/presentation_packs.c src/graphics_settings.c src/config.c src/config_store.c INCLUDE src)
gp_test_program(graphics-renderer-update-test MANUAL SOURCES tests/graphics_renderer_update.c LINK native-render)
add_test(NAME native-graphics-menu-integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/graphics_menu_integration.py)

add_executable(graphics-menu-input-test tests/graphics_menu_input.c src/graphics_settings.c src/config.c src/config_store.c)
target_include_directories(graphics-menu-input-test PRIVATE src ${GP_PCRECOMP_INCLUDES} /usr/include/SDL2)
target_compile_options(graphics-menu-input-test PRIVATE -UNDEBUG -ffunction-sections -fdata-sections)
target_link_options(graphics-menu-input-test PRIVATE -Wl,--gc-sections)
target_link_libraries(graphics-menu-input-test PRIVATE -l:libSDL2-2.0.so.0 m)
add_test(NAME native-graphics-menu-input COMMAND graphics-menu-input-test)

add_executable(control-menu-input-test tests/control_menu_input.c src/bindings.c src/config.c src/config_store.c src/keyboard_config.c)
target_link_libraries(control-menu-input-test PRIVATE hle)
target_compile_options(control-menu-input-test PRIVATE -UNDEBUG -ffunction-sections -fdata-sections)
target_link_options(control-menu-input-test PRIVATE -Wl,--gc-sections)
add_test(NAME native-control-menu-input COMMAND control-menu-input-test)

gp_test_program(legacy-render-test TEST legacy-render-pixels SOURCES tests/legacy_render.c LINK native-render)
set_tests_properties(legacy-render-pixels PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;MESA_GL_VERSION_OVERRIDE=1.4")
# Render thread (docs/RENDER-THREAD.md): the same fixtures with OpenGL called
# directly, recorded and run in place, and on the render thread, each on
# Mesa's software renderer so that they run without a display.
foreach(mode off inplace on)
    add_test(NAME legacy-render-pixels-thread-${mode} COMMAND legacy-render-test)
    set_tests_properties(legacy-render-pixels-thread-${mode} PROPERTIES ENVIRONMENT
        "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;MESA_GL_VERSION_OVERRIDE=1.4;GP_RENDER_THREAD=${mode}")
    add_test(NAME native-batch-pixels-thread-${mode} COMMAND native-batch-pixels-test)
    set_tests_properties(native-batch-pixels-thread-${mode} PROPERTIES ENVIRONMENT
        "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;GP_RENDER_THREAD=${mode}")
endforeach()
# GPU frame limit (docs/RENDER-THREAD.md#gpu-frame-limit): every fixture runs
# with the default limit of two frames; these also run the tightest limit with
# its statistics, on the render thread, through core sync objects and through
# GL_ARB_sync on the OpenGL 1.4 legacy context.
add_test(NAME native-batch-pixels-gpu-frames COMMAND native-batch-pixels-test)
set_tests_properties(native-batch-pixels-gpu-frames PROPERTIES ENVIRONMENT
    "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;GP_RENDER_THREAD=on;GP_GPU_FRAMES=1;GP_GPU_FRAMES_STATS=1")
add_test(NAME legacy-render-pixels-gpu-frames COMMAND legacy-render-test)
set_tests_properties(legacy-render-pixels-gpu-frames PROPERTIES ENVIRONMENT
    "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;MESA_GL_VERSION_OVERRIDE=1.4;GP_RENDER_THREAD=on;GP_GPU_FRAMES=1;GP_GPU_FRAMES_STATS=1")
# The surface program (GP_SURFACE=none) must leave the batch fixture's pixels as they are, with
# the GPU timers on, called directly and through the render thread; the log must show both built.
foreach(mode off on)
    add_test(NAME native-batch-pixels-hold-thread-${mode} COMMAND native-batch-pixels-test)
    set_tests_properties(native-batch-pixels-hold-thread-${mode} PROPERTIES ENVIRONMENT
        "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;GP_RENDER_THREAD=${mode};GP_SURFACE=hold")
    add_test(NAME native-batch-pixels-surface-thread-${mode} COMMAND sh -c
        "out=$(\"$0\" 2>&1); s=$?; printf '%s\\n' \"$out\"; [ $s -eq 0 ] && printf '%s' \"$out\" | grep -q 'Surface program on' && printf '%s' \"$out\" | grep -q 'surface-timers. on'"
        $<TARGET_FILE:native-batch-pixels-test>)
    set_tests_properties(native-batch-pixels-surface-thread-${mode} PROPERTIES ENVIRONMENT
        "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;GP_RENDER_THREAD=${mode};GP_SURFACE=none;GP_SURFACE_TIMERS=1")
endforeach()
add_test(NAME render-queue-generated COMMAND python3 -B ${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_render_queue.py --check)
# Private renderer A/B fixtures: explicit output directories; no player state.
gp_test_program(legacy-submission-test SOURCES tests/legacy_submission.c LINK native-render)
gp_test_program(legacy-submission-benchmark MANUAL SOURCES tests/legacy_submission_benchmark.c LINK native-render)
gp_test_program(flat-memory-test TEST flat-memory-bounds SOURCES tests/flat_memory.c LINK hle)
add_executable(guest-mem-pinned-reads-test tests/guest_mem_pinned_reads.c)
target_include_directories(guest-mem-pinned-reads-test PRIVATE "${PCRECOMP}/runtime/recomp32")
target_link_libraries(guest-mem-pinned-reads-test PRIVATE pthread)
add_test(NAME guest-mem-pinned-reads COMMAND guest-mem-pinned-reads-test)
gp_test_program(legacy-config-test TEST legacy-configuration ARGS "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceLegacy.ini" SOURCES
  tests/legacy_config.c src/config.c INCLUDE src)

# Check the prepared menu and monitor artwork and any optional packs present
# when this build directory is configured.
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/menus/GPoliceMenus.bin")
  set_tests_properties(native-frontend-master-art native-frontend-image-resources PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/menus/replacements/loading-artwork-1536x1024.png")
  set_tests_properties(preserved-frontend-assets PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/monitor/g-police-hq-blind-artifacts-repaired-2773x1191.png")
  set_tests_properties(crt-monitor-assets PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/GPoliceMenuFonts.bin")
  set_tests_properties(menu-fonts-pack PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/hud/GPoliceHUD.bin")
  set_tests_properties(hud-phosphor-art PROPERTIES DISABLED TRUE)
endif()
