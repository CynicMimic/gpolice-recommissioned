#pragma once
#include "display_config.hpp"
#include "controls.hpp"
#include "display.hpp"
#include <filesystem>
namespace woj::mission {
class Monitor;
int play_video(const std::filesystem::path& directory,woj::display::Window&,Monitor&,
               woj::controls::Controls&,const woj::display::Settings&,
               const std::filesystem::path& replay={},const std::filesystem::path& captures={});
}
