# What both games' builds take from the top-level shared/ folder (README.md).
# G-Police (gp1/CMakeLists.txt) and Weapons of Justice (gp2/CMakeLists.txt)
# each include this file and nothing from the other game's folder; the one
# exception is the sequel's use of G-Police's baked weapon-effect meshes.
#
# Sources reach the shared headers by relative paths, for example
# "../../../shared/opengl_version.h" from gp1/src/render, so scripts that
# compile a single file need no extra include directory.
set(GP_SHARED_DIR "${CMAKE_CURRENT_LIST_DIR}")
# The settings body face, embedded as settings/settings_font_data.h, and the
# embed_settings_face() function that G-Police also uses for its titles.
include("${GP_SHARED_DIR}/settings_font.cmake")
