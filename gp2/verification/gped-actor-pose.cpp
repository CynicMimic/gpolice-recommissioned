// Inspect the same Session and attachment scales the native renderer consumes.
#include "session.hpp"
#include <iostream>
#include <set>
using namespace woj::mission;

int main(int argc, char** argv) try {
    if (argc != 2) return 2;
    SDL_Init(SDL_INIT_AUDIO);
    const std::filesystem::path assets(argv[1]);
    auto world = load_world(assets / "world.bin");
    MissionAudio audio(assets / "audio");
    Session session(world, assets, audio, false);
    const auto it = std::find_if(session.scenario.actors.begin(), session.scenario.actors.end(), [](const auto& a){return a.hierarchy >= 26000;});
    if (it == session.scenario.actors.end()) throw std::runtime_error("Linked hierarchy missing");
    const auto& visitor = *it;
    std::set<std::array<int,4>> poses;
    for (int field=1; field<=1100; ++field) {
        session.field(0);
        auto it = session.panel.craft_glow_scales.find(visitor.id);
        if (it != session.panel.craft_glow_scales.end() && poses.insert(it->second).second && poses.size() <= 8) {
            std::cout << "field " << field << " actor " << visitor.id << " hierarchy " << visitor.hierarchy << " scales";
            for (auto scale : it->second) std::cout << ' ' << scale;
            std::cout << '\n';
        }
    }
    std::cout << "unique attachment poses " << poses.size() << " destroyed " << visitor.destroyed << '\n';
    return poses.size() > 1 && visitor.destroyed ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
