#include "mission_files.hpp"
#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace woj::mission {
namespace {
Scenario::Bytes read(const std::filesystem::path& path) {
    std::ifstream src(path,std::ios::binary);
    if (!src) throw std::runtime_error("Cannot read "+path.string());
    return {std::istreambuf_iterator<char>(src),std::istreambuf_iterator<char>()};
}
}
MissionFiles load_mission_files(const std::filesystem::path& dir) {
    MissionFiles result;
    result.cinematic=std::filesystem::exists(dir/"cinematic");
    if (result.cinematic) {
        std::ifstream marker(dir/"cinematic");
        if (!(marker>>result.cinematic_mood) || (std::filesystem::exists(dir/"attract")?(result.cinematic_mood<0 || result.cinematic_mood>14):(result.cinematic_mood<19 || result.cinematic_mood>26)))
            throw std::runtime_error("Invalid cinematic soundtrack manifest");
    }
    int script_id=4867,objective_id=381;
    const auto manifest=dir/"mission.txt";
    if (std::filesystem::exists(manifest)) {
        std::ifstream src(manifest);
        if (!std::getline(src,result.title) || result.title.empty() || !(src>>script_id>>objective_id)
            || script_id<1 || objective_id<1 || objective_id==script_id)
            throw std::runtime_error("Invalid mission asset manifest "+manifest.string());
    } else result.title="Back on Patrol";
    result.script=read(dir/(std::to_string(script_id)+".bin"));
    result.objectives=read(dir/(std::to_string(objective_id)+".bin"));
    std::ifstream weapons(dir/"weapons.txt");
    for (std::string name;std::getline(weapons,name);) result.weapon_names.push_back(name);
    for (const auto& entry:std::filesystem::directory_iterator(dir)) {
        if (entry.path().extension()!=".bin") continue;
        std::string stem=entry.path().stem().string();
        int id=0;
        auto end=stem.data()+stem.size();
        auto parsed=std::from_chars(stem.data(),end,id);
        if (parsed.ec!=std::errc{} || parsed.ptr!=end || id<=0 || id==script_id || id==objective_id) continue;
        result.profiles.emplace(id,read(entry.path()));
    }
    return result;
}
}
