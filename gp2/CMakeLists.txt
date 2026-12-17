cmake_minimum_required(VERSION 3.16)
project(WeaponsOfJustice LANGUAGES CXX)
# Code and data both games share (../shared/README.md).
include("${CMAKE_CURRENT_SOURCE_DIR}/../shared/shared.cmake")
set_property(SOURCE native/mission/frontend.cpp APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/settings")
find_package(SDL2 REQUIRED CONFIG)
add_executable(woj-recommissioned host/main.cpp host/session.cpp)
target_compile_features(woj-recommissioned PRIVATE cxx_std_17)
target_compile_options(woj-recommissioned PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(woj-recommissioned SYSTEM PRIVATE ".local/deps/beetle-pristine")
target_link_libraries(woj-recommissioned PRIVATE SDL2::SDL2)

find_package(OpenGL REQUIRED)
find_package(Freetype REQUIRED)
find_package(ZLIB REQUIRED)
function(embed_hud_face name variable)
    set(path "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/${name}.ttf")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" bytes HEX)
    string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
    set(${variable} "${bytes}" PARENT_SCOPE)
endfunction()
embed_hud_face(GPMapKim hud_kim)
embed_hud_face(GPHudMaz hud_maz)
embed_hud_face(GPHUDSegmentDigits hud_segments)
configure_file(native/mission/hud_faces.hpp.in "${CMAKE_CURRENT_BINARY_DIR}/generated/hud_faces.hpp" @ONLY)
add_library(woj-mission STATIC
    native/mission/crt/monitor.cpp native/mission/crt/room_motion.cpp
    native/mission/session.cpp native/mission/main_menu.cpp native/mission/graphics_menu.cpp native/mission/graphics_page.cpp native/mission/controls_page.cpp native/mission/frontend_blur.cpp native/mission/frame_parts.cpp native/mission/campaign_profile.cpp
    native/mission/fonts.cpp native/mission/frontend.cpp native/mission/menu_preview.cpp native/mission/loading_art.cpp native/mission/render.cpp
    native/mission/hud.cpp native/mission/hud_emblems.cpp native/mission/hud_police_mark.cpp native/mission/hud_letters.cpp native/mission/hud_phosphor.cpp native/mission/urban_hud.cpp native/mission/orbital_hud.cpp
    native/mission/audio.cpp native/mission/music.cpp native/mission/world.cpp native/mission/mission_files.cpp native/mission/program.cpp native/mission/scenario.cpp
    native/mission/steering.cpp native/mission/steering_duel.cpp native/mission/steering_road.cpp native/mission/steering_traffic.cpp native/mission/ambient_traffic.cpp
    native/mission/scenario_steering.cpp
    native/mission/collision.cpp native/mission/collision_debris.cpp native/mission/asteroid.cpp native/mission/sky.cpp
    native/mission/vehicle.cpp native/mission/vehicle_road.cpp native/mission/vehicle_raptor.cpp
    native/mission/armament.cpp
    native/mission/flight.cpp native/mission/flight_combat.cpp native/mission/remaster_effects.cpp native/mission/surface_marks.cpp
    native/mission/crash_log.cpp native/mission/display_config.cpp native/mission/display.cpp native/mission/graphics.cpp native/mission/palette_gamma.cpp native/mission/shadows.cpp native/mission/bloom_catalog.cpp
    native/mission/frame_interpolation.cpp native/mission/frame_pacing.cpp native/mission/fps_counter.cpp
    native/mission/frame_queue.cpp native/mission/controls_config.cpp native/mission/controls.cpp native/mission/debug_tools.cpp native/mission/save_game.cpp)
target_compile_features(woj-mission PUBLIC cxx_std_17)
target_compile_options(woj-mission PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(woj-mission PUBLIC native/mission)
# [Graphics] Effects = low draws the first game's baked weapon-effect meshes
# (docs/WEAPON-EFFECTS.md). The generated header is shared, not copied.
set_property(SOURCE native/mission/remaster_effects.cpp APPEND PROPERTY INCLUDE_DIRECTORIES
    "${CMAKE_CURRENT_SOURCE_DIR}/../gp1/src/render")
# GPoliceWOJ.ini: the tracked template is also the executable's built-in first-run file.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceWOJ.ini)
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceWOJ.ini WOJ_CONFIG_TEMPLATE)
configure_file(native/mission/config_template.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/generated/config_template.hpp @ONLY)
target_include_directories(woj-mission PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(crt_dir "${CMAKE_CURRENT_SOURCE_DIR}/native/mission/crt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${crt_dir}/crt_composite.glsl" "${crt_dir}/crt_glow.glsl")
file(READ "${crt_dir}/crt_composite.glsl" CRT_COMPOSITE)
file(READ "${crt_dir}/crt_glow.glsl" CRT_GLOW)
configure_file("${crt_dir}/shaders.hpp.in" "${CMAKE_CURRENT_BINARY_DIR}/generated/crt_shaders.hpp" @ONLY)
set(monitor_master "${CMAKE_CURRENT_SOURCE_DIR}/docs/images/dispatch-console-deck-final.png")
set(monitor_pack "${CMAKE_CURRENT_BINARY_DIR}/WOJMonitor.bin")
add_custom_command(OUTPUT "${monitor_pack}"
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/tools/build-monitor-pack.py" "${monitor_master}" "${monitor_pack}"
    DEPENDS tools/build-monitor-pack.py "${monitor_master}" VERBATIM)
add_custom_target(woj-monitor-pack DEPENDS "${monitor_pack}")
add_executable(woj-menu-audio-check EXCLUDE_FROM_ALL verification/native-menu-audio.cpp)
target_link_libraries(woj-menu-audio-check PRIVATE woj-mission)
target_link_options(woj-menu-audio-check PRIVATE -Wl,--wrap=SDL_QueueAudio)

add_executable(woj-remaster-audio-check EXCLUDE_FROM_ALL verification/native-remaster-audio.cpp)
target_link_libraries(woj-remaster-audio-check PRIVATE woj-mission)
target_link_options(woj-remaster-audio-check PRIVATE -Wl,--wrap=SDL_QueueAudio)

add_executable(woj-save-check EXCLUDE_FROM_ALL native/mission/tests/saves.cpp)
target_link_libraries(woj-save-check PRIVATE woj-mission)
add_executable(woj-campaign-profile-check EXCLUDE_FROM_ALL native/mission/tests/campaign_profile.cpp)
target_link_libraries(woj-campaign-profile-check PRIVATE woj-mission)
add_executable(woj-bolt-render-check EXCLUDE_FROM_ALL verification/native-bolt-render.cpp)
target_link_libraries(woj-bolt-render-check PRIVATE woj-mission)
add_executable(woj-blast-render-check EXCLUDE_FROM_ALL verification/native-blast-render.cpp)
target_link_libraries(woj-blast-render-check PRIVATE woj-mission)
add_executable(woj-marks-render-check EXCLUDE_FROM_ALL verification/native-marks-render.cpp)
target_link_libraries(woj-marks-render-check PRIVATE woj-mission)
add_executable(woj-fall-render-check EXCLUDE_FROM_ALL verification/native-fall-render.cpp)
target_link_libraries(woj-fall-render-check PRIVATE woj-mission)
add_executable(woj-hud-phosphor-check EXCLUDE_FROM_ALL verification/native-hud-phosphor.cpp)
target_link_libraries(woj-hud-phosphor-check PRIVATE woj-mission)

add_executable(woj-faction-emblems-check EXCLUDE_FROM_ALL verification/native-faction-emblems.cpp)
target_link_libraries(woj-faction-emblems-check PRIVATE woj-mission)

add_executable(woj-hud-letter-check EXCLUDE_FROM_ALL verification/native-hud-letters.cpp)
target_link_libraries(woj-hud-letter-check PRIVATE woj-mission)

add_executable(woj-font-check EXCLUDE_FROM_ALL verification/native-fonts.cpp)
target_link_libraries(woj-font-check PRIVATE woj-mission)
add_executable(woj-loading-art-check EXCLUDE_FROM_ALL verification/native-loading-art.cpp)
target_link_libraries(woj-loading-art-check PRIVATE woj-mission)
add_executable(woj-frontend-blur-check EXCLUDE_FROM_ALL verification/native-frontend-blur.cpp)
target_link_libraries(woj-frontend-blur-check PRIVATE woj-mission)

add_executable(woj-graphics-orbit-check EXCLUDE_FROM_ALL verification/native-graphics-orbit.cpp)
target_link_libraries(woj-graphics-orbit-check PRIVATE woj-mission)
add_executable(woj-display-check EXCLUDE_FROM_ALL native/mission/tests/display_config.cpp)
target_link_libraries(woj-display-check PRIVATE woj-mission)
add_executable(woj-controls-check EXCLUDE_FROM_ALL native/mission/tests/controls.cpp)
target_link_libraries(woj-controls-check PRIVATE woj-mission)
add_executable(woj-hover-down-check EXCLUDE_FROM_ALL native/mission/tests/hover_down.cpp)
target_link_libraries(woj-hover-down-check PRIVATE woj-mission)
add_executable(woj-frame-interpolation-check EXCLUDE_FROM_ALL native/mission/tests/frame_interpolation.cpp)
target_link_libraries(woj-frame-interpolation-check PRIVATE woj-mission)
add_executable(woj-remaster-effects-check EXCLUDE_FROM_ALL native/mission/tests/remaster_effects.cpp)
target_link_libraries(woj-remaster-effects-check PRIVATE woj-mission)
add_executable(woj-surface-marks-check EXCLUDE_FROM_ALL native/mission/tests/surface_marks.cpp)
target_link_libraries(woj-surface-marks-check PRIVATE woj-mission)
add_executable(woj-frame-pacing-check EXCLUDE_FROM_ALL native/mission/tests/frame_pacing.cpp)
target_link_libraries(woj-frame-pacing-check PRIVATE woj-mission)
add_executable(woj-depth-precision-check EXCLUDE_FROM_ALL verification/native-depth-precision.cpp)
target_link_libraries(woj-depth-precision-check PRIVATE woj-mission)
add_executable(woj-civilian-contact-check EXCLUDE_FROM_ALL native/mission/tests/civilian_contacts.cpp)
target_link_libraries(woj-civilian-contact-check PRIVATE woj-mission)
add_executable(woj-civilian-destruction-check EXCLUDE_FROM_ALL verification/native-civilian-destruction.cpp)
target_link_libraries(woj-civilian-destruction-check PRIVATE woj-mission)
add_executable(woj-wide-breakup-check EXCLUDE_FROM_ALL verification/native-wide-breakup.cpp)
target_link_libraries(woj-wide-breakup-check PRIVATE woj-mission)
add_executable(woj-wide-gameplay-check EXCLUDE_FROM_ALL verification/native-wide-gameplay.cpp)
target_link_libraries(woj-wide-gameplay-check PRIVATE woj-mission)
target_link_libraries(woj-mission PUBLIC SDL2::SDL2 OpenGL::GL PRIVATE Freetype::Freetype ZLIB::ZLIB)
add_executable(woj-native-mission native/mission/mission_loading.cpp native/mission/main.cpp native/mission/video.cpp)
if(EXISTS "${monitor_master}")
    add_dependencies(woj-native-mission woj-monitor-pack)
endif()
include(native/mission/gped_preview.cmake)
target_compile_options(woj-native-mission PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(woj-native-mission PRIVATE woj-mission)
add_executable(woj-patrol-pilot EXCLUDE_FROM_ALL verification/native-patrol-pilot.cpp)
target_link_libraries(woj-patrol-pilot PRIVATE woj-mission)
add_executable(woj-urban-destruction-check EXCLUDE_FROM_ALL verification/native-urban-destruction.cpp)
target_link_libraries(woj-urban-destruction-check PRIVATE woj-mission)
add_executable(woj-placed-view EXCLUDE_FROM_ALL verification/native-placed-view.cpp)
target_link_libraries(woj-placed-view PRIVATE woj-mission)
add_executable(woj-campaign-pilot EXCLUDE_FROM_ALL verification/native-mission-pilot.cpp)
target_link_libraries(woj-campaign-pilot PRIVATE woj-mission)
add_executable(woj-camera-check EXCLUDE_FROM_ALL verification/native-camera.cpp)
target_link_libraries(woj-camera-check PRIVATE woj-mission)
add_executable(woj-epp-check EXCLUDE_FROM_ALL verification/native-epp.cpp)
target_link_libraries(woj-epp-check PRIVATE woj-mission)
add_executable(woj-team-defense-check EXCLUDE_FROM_ALL verification/native-team-defense.cpp)
target_link_libraries(woj-team-defense-check PRIVATE woj-mission)
add_executable(woj-ground-orders-check EXCLUDE_FROM_ALL verification/native-ground-orders.cpp)
target_link_libraries(woj-ground-orders-check PRIVATE woj-mission)
add_executable(woj-restart-check EXCLUDE_FROM_ALL verification/native-restart.cpp)
target_link_libraries(woj-restart-check PRIVATE woj-mission)
add_executable(woj-audio-pause-check EXCLUDE_FROM_ALL native/mission/tests/audio_pause.cpp)
target_link_libraries(woj-audio-pause-check PRIVATE woj-mission)
add_executable(woj-camera-motion-check EXCLUDE_FROM_ALL native/mission/tests/camera_motion.cpp)
target_link_libraries(woj-camera-motion-check PRIVATE woj-mission)
add_executable(woj-camera-schedule-check EXCLUDE_FROM_ALL verification/native-camera-schedule.cpp)
target_link_libraries(woj-camera-schedule-check PRIVATE woj-mission)
add_executable(woj-aircraft-schedule-check EXCLUDE_FROM_ALL verification/native-aircraft-schedule-integration.cpp)
target_link_libraries(woj-aircraft-schedule-check PRIVATE woj-mission)
add_executable(woj-orbital-residue-check EXCLUDE_FROM_ALL verification/native-orbital-residue.cpp)
target_link_libraries(woj-orbital-residue-check PRIVATE woj-mission)
add_executable(woj-target-acquisition-check EXCLUDE_FROM_ALL verification/native-target-acquisition-integration.cpp)
target_link_libraries(woj-target-acquisition-check PRIVATE woj-mission)
add_executable(woj-target-hud-check EXCLUDE_FROM_ALL verification/native-target-hud-render.cpp)
target_link_libraries(woj-target-hud-check PRIVATE woj-mission)
add_executable(woj-target-scan-check EXCLUDE_FROM_ALL verification/native-target-scan-render.cpp)
target_link_libraries(woj-target-scan-check PRIVATE woj-mission)
add_executable(woj-movie-timing-check EXCLUDE_FROM_ALL verification/native-movie-timing.cpp)
target_link_libraries(woj-movie-timing-check PRIVATE woj-mission)
add_executable(woj-movie-tail-check EXCLUDE_FROM_ALL verification/native-movie-tail.cpp)
target_link_libraries(woj-movie-tail-check PRIVATE woj-mission)
add_executable(woj-movie-fade-check EXCLUDE_FROM_ALL verification/native-movie-fade-render.cpp)
target_link_libraries(woj-movie-fade-check PRIVATE woj-mission)
add_executable(woj-music-one-shot-check EXCLUDE_FROM_ALL native/mission/tests/music_one_shot.cpp)
target_link_libraries(woj-music-one-shot-check PRIVATE woj-mission)

add_executable(woj-cannon-effects-check EXCLUDE_FROM_ALL verification/native-cannon-effects.cpp)
target_link_libraries(woj-cannon-effects-check PRIVATE woj-mission)

add_executable(woj-raptor-orders-check EXCLUDE_FROM_ALL verification/native-raptor-orders.cpp)
target_link_libraries(woj-raptor-orders-check PRIVATE woj-mission)
add_executable(woj-explosive-effects-check EXCLUDE_FROM_ALL verification/native-explosive-render.cpp)
target_link_libraries(woj-explosive-effects-check PRIVATE woj-mission)
add_executable(woj-smoke-effects-check EXCLUDE_FROM_ALL verification/native-smoke-render.cpp)
target_link_libraries(woj-smoke-effects-check PRIVATE woj-mission)
add_executable(woj-epp-orbit-render-check EXCLUDE_FROM_ALL verification/native-epp-orbit-render.cpp)
target_link_libraries(woj-epp-orbit-render-check PRIVATE woj-mission)
add_executable(woj-orion-render-check EXCLUDE_FROM_ALL verification/native-orion-render.cpp)
target_link_libraries(woj-orion-render-check PRIVATE woj-mission)
add_executable(woj-fragment-render-check EXCLUDE_FROM_ALL verification/native-fragment-render.cpp)
target_link_libraries(woj-fragment-render-check PRIVATE woj-mission)
add_executable(woj-fragment-check EXCLUDE_FROM_ALL verification/native-fragments.cpp)
target_link_libraries(woj-fragment-check PRIVATE woj-mission)
add_executable(woj-fragment-secondary-check EXCLUDE_FROM_ALL verification/native-fragment-secondary.cpp)
target_link_libraries(woj-fragment-secondary-check PRIVATE woj-mission)
add_executable(woj-missile-visibility-check EXCLUDE_FROM_ALL verification/native-missile-visibility.cpp)
target_link_libraries(woj-missile-visibility-check PRIVATE woj-mission)
add_executable(woj-effect-transform-check EXCLUDE_FROM_ALL verification/native-effect-transform.cpp)
target_link_libraries(woj-effect-transform-check PRIVATE woj-mission)

add_executable(woj-ground-dispatch-check EXCLUDE_FROM_ALL verification/native-ground-dispatch.cpp)
target_link_libraries(woj-ground-dispatch-check PRIVATE woj-mission)

add_executable(woj-radar-render-check EXCLUDE_FROM_ALL verification/native-radar-render.cpp)
target_link_libraries(woj-radar-render-check PRIVATE woj-mission)

add_executable(woj-starburst-check EXCLUDE_FROM_ALL verification/native-starburst.cpp)
target_link_libraries(woj-starburst-check PRIVATE woj-mission)
add_executable(woj-starburst-render-check EXCLUDE_FROM_ALL verification/native-starburst-render.cpp)
target_link_libraries(woj-starburst-render-check PRIVATE woj-mission)
add_executable(woj-orbital-hud-check EXCLUDE_FROM_ALL verification/native-orbital-hud.cpp)
target_link_libraries(woj-orbital-hud-check PRIVATE woj-mission)
add_executable(woj-dropship-departure-check EXCLUDE_FROM_ALL verification/native-dropship-departure.cpp)
target_link_libraries(woj-dropship-departure-check PRIVATE woj-mission)
add_executable(woj-orbital-hud-render-check EXCLUDE_FROM_ALL verification/native-orbital-hud-render.cpp)
target_link_libraries(woj-orbital-hud-render-check PRIVATE woj-mission)
add_executable(woj-camera-axes-check EXCLUDE_FROM_ALL verification/native-camera-axes.cpp)
target_include_directories(woj-camera-axes-check PRIVATE native/mission)
add_executable(woj-placed-turrets-check EXCLUDE_FROM_ALL verification/native-placed-turrets.cpp)
target_link_libraries(woj-placed-turrets-check PRIVATE woj-mission)
add_executable(woj-placed-turret-render-check EXCLUDE_FROM_ALL verification/native-placed-turret-render.cpp)
target_link_libraries(woj-placed-turret-render-check PRIVATE woj-mission)
add_executable(woj-flyby-camera-check EXCLUDE_FROM_ALL verification/native-flyby-camera.cpp)
target_link_libraries(woj-flyby-camera-check PRIVATE woj-mission)
add_executable(woj-cockpit-render-check EXCLUDE_FROM_ALL verification/native-cockpit-render.cpp)
target_link_libraries(woj-cockpit-render-check PRIVATE woj-mission)
add_executable(woj-proximity-poll-check EXCLUDE_FROM_ALL verification/native-proximity-poll.cpp)
target_link_libraries(woj-proximity-poll-check PRIVATE woj-mission)

add_executable(woj-destruction-feedback-check verification/native-destruction-feedback.cpp)
target_include_directories(woj-destruction-feedback-check PRIVATE native/mission)
add_executable(woj-destruction-feedback-render-check verification/native-destruction-feedback-render.cpp)
target_link_libraries(woj-destruction-feedback-render-check PRIVATE woj-mission)

add_executable(woj-aircraft-pending-check EXCLUDE_FROM_ALL verification/native-aircraft-pending.cpp)
target_link_libraries(woj-aircraft-pending-check PRIVATE woj-mission)
add_executable(woj-special-cannon-check verification/native-special-cannon.cpp)
target_include_directories(woj-special-cannon-check PRIVATE native/mission)

add_executable(woj-target-registry-check EXCLUDE_FROM_ALL verification/native-target-registry.cpp)
target_link_libraries(woj-target-registry-check PRIVATE woj-mission)

add_executable(woj-ground-phase-check EXCLUDE_FROM_ALL verification/native-ground-phase.cpp)
target_link_libraries(woj-ground-phase-check PRIVATE woj-mission)

add_executable(woj-aircraft-motion-sample-check EXCLUDE_FROM_ALL verification/native-aircraft-motion-sample.cpp)
target_link_libraries(woj-aircraft-motion-sample-check PRIVATE woj-mission)

add_executable(woj-gate-field-check EXCLUDE_FROM_ALL verification/native-gate-field.cpp)
target_include_directories(woj-gate-field-check PRIVATE native/mission)
add_executable(woj-moving-lights-check EXCLUDE_FROM_ALL verification/native-moving-lights.cpp)
target_include_directories(woj-moving-lights-check PRIVATE native/mission)
add_executable(woj-turret-scheduler-check EXCLUDE_FROM_ALL verification/native-turret-scheduler.cpp)
target_link_libraries(woj-turret-scheduler-check PRIVATE woj-mission)
add_executable(woj-urban-presentation-check EXCLUDE_FROM_ALL verification/native-urban-presentation.cpp)
target_link_libraries(woj-urban-presentation-check PRIVATE woj-mission)


add_executable(woj-missile-contact-visibility-check EXCLUDE_FROM_ALL verification/native-missile-contact-visibility.cpp)
target_link_libraries(woj-missile-contact-visibility-check PRIVATE woj-mission)

add_executable(woj-infantry-idle-check EXCLUDE_FROM_ALL verification/native-infantry-idle.cpp)
target_link_libraries(woj-infantry-idle-check PRIVATE woj-mission)

add_executable(woj-aircraft-breakup-check EXCLUDE_FROM_ALL verification/native-aircraft-breakup.cpp)
target_link_libraries(woj-aircraft-breakup-check PRIVATE woj-mission)

add_executable(woj-aircraft-breakup-route-check EXCLUDE_FROM_ALL verification/native-aircraft-breakup-route.cpp)
target_link_libraries(woj-aircraft-breakup-route-check PRIVATE woj-mission)

add_executable(woj-aircraft-breakup-render-check EXCLUDE_FROM_ALL verification/native-aircraft-breakup-render.cpp)
target_link_libraries(woj-aircraft-breakup-render-check PRIVATE woj-mission)

add_executable(woj-aircraft-fragments-check EXCLUDE_FROM_ALL verification/native-aircraft-fragments.cpp)
target_link_libraries(woj-aircraft-fragments-check PRIVATE woj-mission)

add_executable(woj-urban-drawable-check EXCLUDE_FROM_ALL verification/native-urban-drawable.cpp)
target_link_libraries(woj-urban-drawable-check PRIVATE woj-mission)

add_executable(woj-orbital-breakup-render-check EXCLUDE_FROM_ALL verification/native-orbital-breakup-render.cpp)
target_link_libraries(woj-orbital-breakup-render-check PRIVATE woj-mission)

add_executable(woj-orbital-combat-render-check EXCLUDE_FROM_ALL verification/native-orbital-combat-render.cpp)
target_link_libraries(woj-orbital-combat-render-check PRIVATE woj-mission)

add_executable(woj-aircraft-lethal-check EXCLUDE_FROM_ALL verification/native-aircraft-lethal.cpp)
target_link_libraries(woj-aircraft-lethal-check PRIVATE woj-mission)

add_executable(woj-scripted-asteroid-effects-check EXCLUDE_FROM_ALL verification/native-scripted-asteroid-effects.cpp)
target_link_libraries(woj-scripted-asteroid-effects-check PRIVATE woj-mission)

add_executable(woj-scripted-asteroid-check EXCLUDE_FROM_ALL verification/native-scripted-asteroid.cpp)
target_link_libraries(woj-scripted-asteroid-check PRIVATE woj-mission)

add_executable(woj-scripted-asteroid-route-check EXCLUDE_FROM_ALL verification/native-scripted-asteroid-route.cpp)
target_link_libraries(woj-scripted-asteroid-route-check PRIVATE woj-mission)

add_executable(woj-scripted-asteroid-render-check EXCLUDE_FROM_ALL verification/native-scripted-asteroid-render.cpp)
target_link_libraries(woj-scripted-asteroid-render-check PRIVATE woj-mission)

add_executable(woj-motion-blur-check EXCLUDE_FROM_ALL verification/native-motion-blur.cpp)
target_link_libraries(woj-motion-blur-check PRIVATE woj-mission)
add_executable(woj-shadows-check EXCLUDE_FROM_ALL verification/native-shadows.cpp)
target_link_libraries(woj-shadows-check PRIVATE woj-mission)
add_executable(woj-profile-check EXCLUDE_FROM_ALL verification/native-profile.cpp)
target_link_libraries(woj-profile-check PRIVATE woj-mission)
add_executable(woj-shadow-scenes-check EXCLUDE_FROM_ALL verification/native-shadow-scenes.cpp)
target_link_libraries(woj-shadow-scenes-check PRIVATE woj-mission)

add_executable(woj-context-check EXCLUDE_FROM_ALL verification/native-context-check.cpp)
target_link_libraries(woj-context-check PRIVATE woj-mission)

# Continuous rendered catalogue checks; private configuration is mandatory.
add_executable(woj-tier-sweep EXCLUDE_FROM_ALL verification/native-tier-sweep.cpp)
target_link_libraries(woj-tier-sweep PRIVATE woj-mission)

# Private synthetic menu states; no runtime fixture switch in the player binary.
add_executable(woj-menu-flow-check EXCLUDE_FROM_ALL verification/native-menu-flow.cpp)
target_link_libraries(woj-menu-flow-check PRIVATE woj-mission)
# Campaign route authoring (docs/EARNED-CAMPAIGN.md); not part of the game.
add_executable(woj-story-dump EXCLUDE_FROM_ALL verification/pilot/story-dump.cpp)
target_link_libraries(woj-story-dump PRIVATE woj-mission)
add_executable(woj-story-pilot EXCLUDE_FROM_ALL verification/pilot/story-pilot.cpp)
target_link_libraries(woj-story-pilot PRIVATE woj-mission)
# Forced-state success-tail check (docs/native-mission-scenario.md#success-tail--1-december-2026).
add_executable(woj-success-tail-check EXCLUDE_FROM_ALL verification/pilot/success-tail-check.cpp)
target_link_libraries(woj-success-tail-check PRIVATE woj-mission)
# Hoop-course route authoring (docs/HOOP-ROUTES.md); not part of the game.
add_executable(woj-hoop-pilot EXCLUDE_FROM_ALL verification/pilot/hoop-pilot.cpp)
target_link_libraries(woj-hoop-pilot PRIVATE woj-mission)

# The reference test uses locally reproduced OEM gamma values.
set(gamma_ref "${CMAKE_CURRENT_BINARY_DIR}/generated/gamma_reference.inc")
add_custom_command(OUTPUT "${gamma_ref}"
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/tools/build-gamma-reference.py" "${gamma_ref}"
    DEPENDS tools/build-gamma-reference.py ../gp1/scripts/catalog_bloom_gamma.py VERBATIM)
target_sources(woj-display-check PRIVATE "${gamma_ref}")
target_include_directories(woj-display-check PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
