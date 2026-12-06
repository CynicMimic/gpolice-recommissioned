#include "program.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>

namespace woj::mission {
int mission_word(const MissionBytes& data, int at) {
    if (at < 0 || static_cast<std::size_t>(at) + 4 > data.size())
        throw std::runtime_error("Mission word outside resource");
    auto p = data.data() + at;
    return static_cast<std::int32_t>(std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8)
            | (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24));
}

int mission_half(const MissionBytes& data, int at) {
    if (at < 0 || static_cast<std::size_t>(at) + 2 > data.size())
        throw std::runtime_error("Mission halfword outside resource");
    return int(data[at]) | (int(data[at+1]) << 8);
}

namespace {
using Index = std::unordered_map<int,int>;
constexpr unsigned condition_format[] = {
    0,6,8,6,4,4,2,3,2,3,2,3,3,7,1,1,2,5,5,2,2,9,9,9,5,2,2,10,3,9,9,22,22,2,2,0,0,0,6,5,4
};
constexpr unsigned action_format[] = {
    10,10,12,12,12,11,11,11,12,15,14,14,0,11,11,14,14,10,10,16,14,11,12,17,17,0,
    0,13,12,18,12,14,13,14,0,12,13,11,14,12,11,12,12,19,19,20,20,13,12,12,11,12,
    21,21,12,21,21,15,20,12,21,14,11,11
};
// SCES-01625 80040334 / 8004047c. Format numbers are scoped to the table.
// An uppercase event operand can hold a null pointer, as in a Count condition.
constexpr std::string_view operands[] = {
    "", "TTT", "ei", "ee", "eeiii", "i", "ii", "Ti", "ii", "eii", "t", "e",
    "ee", "ei", "i", "m", "ti", "ii", "iiii", "eei", "iiii", "eeiiii", "eeiiiiii"
};

int checked_offset(const MissionBytes& bytes, int pos) {
    if (pos < 0 || (pos & 3) || static_cast<std::size_t>(pos) + 4 > bytes.size())
        throw std::runtime_error("Invalid aligned PAL script offset " + std::to_string(pos));
    return pos;
}

int ref(const Index& index, int value, char kind) {
    auto found = index.find(value);
    if (found != index.end()) return found->second;
    // The loader patches the negative entity operands and null entity pointer
    // separately. Keep their bit patterns outside the list-index namespace.
    if (kind == 'e' && value <= 0) return value ? value : std::numeric_limits<int>::min();
    if (kind == 'T' && value == 0) return -1;
    throw std::runtime_error("Invalid PAL " + std::string(1,kind) + " reference " + std::to_string(value));
}
}

Program decode_program(const MissionBytes& bytes) {
    Program out;
    Index entities, messages, events;
    int next = mission_word(bytes,8);
    for (int i=0; i<mission_half(bytes,0); ++i) {
        if (next < 20 || !entities.emplace(checked_offset(bytes,next),i).second)
            throw std::runtime_error("Invalid object chain in PAL script");
        out.objects.push_back(next);
        next = mission_word(bytes,next);
    }
    if (next) throw std::runtime_error("Unterminated PAL object chain");
    auto offsets = [&](int count_at, int table_at, Index& index) {
        std::vector<int> values;
        int table = checked_offset(bytes,mission_word(bytes,table_at));
        for (int i=0; i<mission_half(bytes,count_at); ++i) {
            int at = checked_offset(bytes,mission_word(bytes,table+4*i));
            if (!index.emplace(at,i).second) throw std::runtime_error("Duplicate PAL table entry");
            values.push_back(at);
        }
        return values;
    };
    out.messages = offsets(2,12,messages);
    auto triggers = offsets(4,16,events);
    auto args = [&](std::string_view signature, int pos) {
        std::vector<int> result;
        for (char kind : signature) {
            int v = mission_word(bytes,checked_offset(bytes,pos));
            switch (kind) {
            case 'e': v=ref(entities,v,kind); break;
            case 't': case 'T': v=ref(events,v,kind); break;
            case 'm': v=ref(messages,v,kind); break;
            case 'i': break;
            default: throw std::logic_error("Unknown PAL operand type");
            }
            result.push_back(v);
            pos += 4;
        }
        return result;
    };
    for (int at : triggers) {
        if (mission_half(bytes,at) != static_cast<int>(out.events.size()))
            throw std::runtime_error("Invalid PAL event number");
        unsigned test = bytes.at(at+2), count=bytes.at(at+3);
        if (test >= std::size(condition_format)) throw std::runtime_error("Invalid PAL condition");
        // Condition format 10 is counter kind and threshold. Action format 10 is an event pointer.
        const auto signature=test==27 ? std::string_view("ii") : operands[condition_format[test]];
        Event event{test,args(signature,mission_word(bytes,at+4)),{}};
        for (unsigned j=0; j<count; ++j) {
            int a = checked_offset(bytes,mission_word(bytes,mission_word(bytes,at+8)+4*j));
            unsigned code = mission_word(bytes,a);
            if (code >= std::size(action_format)) throw std::runtime_error("Invalid PAL action");
            if (code==29) {
                // MAING reads this action inline as a signed weapon count per inventory slot.
                if (a < 0 || std::size_t(a)+19>bytes.size())
                    throw std::runtime_error("Invalid mission rearm payload");
                std::vector<int> counts;
                for (int i=0; i<15; ++i) {
                    const int n=bytes[a+4+i];
                    counts.push_back(n < 128 ? n : n-256);
                }
                event.actions.push_back({code,std::move(counts)});
            } else {
                event.actions.push_back({code,args(operands[action_format[code]],a+4)});
            }
        }
        out.events.push_back(std::move(event));
    }
    // In all 45 PAL routes event zero is Startup/Appear(player). Testing
    // Ground selects record 76. The other authored routes select record 4.
    if (out.events.empty() || out.events[0].test!=0 || out.events[0].actions.size()!=1 ||
        out.events[0].actions[0].code!=5)
        throw std::runtime_error("Missing player deployment event");
    out.player=out.events[0].actions[0].args.at(0);
    if (out.player<0 || static_cast<std::size_t>(out.player)>=out.objects.size())
        throw std::runtime_error("Invalid player deployment record");
    return out;
}
}
