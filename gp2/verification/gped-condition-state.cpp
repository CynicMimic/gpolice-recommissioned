// Run the native callbacks against the custom MOB emitted by gped-conditions.py.
#include "mission_files.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const auto files = load_mission_files(argv[1]);
    Scenario scenario(files.script, files.objectives, files.profiles);
    auto require = [](bool ok, const char* detail) {
        if (!ok) throw std::runtime_error(detail);
    };
    constexpr int target = 20;
    const auto& craft = scenario.actors.at(target);
    require(craft.active && craft.side == 1 && craft.hull == 437, "singleton IsInGame participant");
    require(scenario.flag(1) && scenario.flag(2), "empty team NotIsInGame, both selectors");
    require(!scenario.flag(3) && !scenario.flag(4), "empty team IsInGame, both selectors");
    require(!scenario.flag(5) && !scenario.flag(6) && !scenario.flag(7), "premature disabled or attack event");
    require(!scenario.flag(10) && !scenario.flag(11), "premature removal or kill event");

    scenario.playerCommand(WeaponEffect::ground_team, target);
    require(scenario.flag(8) && !scenario.flag(9), "named target received GroundTeamSent");
    scenario.playerCommand(WeaponEffect::ground_team, -1);
    require(scenario.flag(9), "no-target GroundTeamSent");
    scenario.damage(target, 1, scenario.player_id, true);
    require(scenario.flag(5) && scenario.flag(6) && scenario.flag(7), "EPP disable, Attacked or AttackedBySide");
    require(craft.disabled && scenario.flag(13), "wreck or disabled actor no longer in game");
    require(!scenario.flag(10) && !scenario.flag(11), "disabled actor was counted as a kill");
    scenario.damage(target, 10000, scenario.player_id);
    require(!craft.active && scenario.enemy_kills == 1, "player kill and removal");
    require(scenario.flag(10) && scenario.flag(11), "empty enemy side and enemy kill threshold");
    require(!scenario.flag(12), "premature civilian kill threshold");
    scenario.playerKill(1);
    require(scenario.civilian_kills == 1 && scenario.flag(12), "civilian kill threshold");
    scenario.editor_state(std::cout);
    std::cout << "\n";
}
