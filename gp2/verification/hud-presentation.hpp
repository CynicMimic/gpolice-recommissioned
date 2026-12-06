#pragma once

#include "render.hpp"

#include <string_view>

// The existing fixtures can exercise either instrument path with the same input.
inline woj::mission::Presentation fixture_hud_presentation(int& argc, char** argv) {
    woj::mission::Presentation presentation;
    if (argc > 1 && std::string_view(argv[argc - 1]) == "--hd-instruments") {
        presentation.hd_instruments = true;
        --argc;
    }
    return presentation;
}
