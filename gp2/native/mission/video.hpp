#pragma once
#include "display_config.hpp"
#include "controls.hpp"
#include "display.hpp"
#include <filesystem>
namespace woj::mission {
class MonitorCamera;
class Monitor;
std::filesystem::path prepare_menu_video(const std::filesystem::path& launcher,int number);
int play_menu_video(const std::filesystem::path& directory,woj::display::Window&,Monitor&,
                    woj::controls::Controls&,const woj::display::Settings&);
int run_video(const std::filesystem::path& directory,const std::filesystem::path& replay,
              const std::filesystem::path& captures,const woj::display::Settings& display,
              const woj::controls::Settings& controls,MonitorCamera& camera);
}
