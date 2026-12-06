#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace woj::campaign {
struct Performance {
    std::array<std::uint8_t,16> bytes{};
    bool completed() const {return bytes[10]&0x80;}
    std::uint32_t seconds() const {return std::uint32_t(bytes[4]) | std::uint32_t(bytes[5])<<8 | std::uint32_t(bytes[6])<<16 | std::uint32_t(bytes[7])<<24;}
    void seconds(std::uint32_t value) {for(int i=0;i<4;++i)bytes[4+i]=std::uint8_t(value>>(8*i));}
};
struct PerformanceSummary {std::array<int,3> levels{};std::array<std::uint32_t,3> seconds{};}; // Easy/Normal/Hard
// Runtime-only campaign state. Explicit Save writes it; menu/mission changes
// carry encode() in one argv value and never create an autosave.
struct Profile {
    bool started=false;
    int difficulty=1, selected_story=1, last_completed=0;
    // Overall (also Easy), Normal, Hard selector limits, one-based.
    std::array<int,3> story_limit{1,1,1};
    // Movies, Music, Missions, Artwork1..5. Bits follow the original lists.
    std::array<std::uint32_t,8> database{1,0,0,7,0,0,0,0};
    bool performance_present=false;
    std::array<Performance,90> performance{};
    void record_story(int number,const Performance&);
    PerformanceSummary summary() const;
    void new_game(int selected_difficulty);
    void complete_story(int number,bool reward_flag_33=false);
    void complete_bonus(int number);
    // Returns 0 for invalid, 1 for an ordinary campaign password, 2 UTOPIA,
    // 3 PLINTH (Credits). Unreachable retail debug passwords stay invalid.
    int apply_password(std::string_view);
    bool unlocked(int row,int index) const;
    int mission_limit() const;
};
const char* difficulty_name(int);
// Original result-to-movie mapping; 0 means return directly to the menu.
int intermission_movie(int completed_story,bool no_failed_objectives);
std::string encode(const Profile&);
Profile decode(std::string_view);
}
