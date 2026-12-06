#pragma once
#include <filesystem>
#include <functional>
#include <string>

namespace woj::mission {
// The worker owns the disc/cache lock. The caller owns the live window and
// services it while waiting. Leaving via an exception cancels the worker.
std::filesystem::path prepare_selection(const std::filesystem::path& launcher,
    const std::filesystem::path& menu,const std::string& phase,const std::string& kind,
    int number,const std::function<void(int)>& service);
}
