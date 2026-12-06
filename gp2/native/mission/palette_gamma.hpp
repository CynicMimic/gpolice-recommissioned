#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <vector>

namespace woj::mission {
// GP1's RGB6 palette operation, retaining GP2's RGB6 -> RGB8 expansion.
// Normal (0) deliberately preserves the sequel's original colours exactly.
std::array<unsigned char,64> gamma_palette_table(int adjustment);
std::uint64_t gamma_fingerprint(const unsigned char*,std::size_t);
class PaletteGamma {
public:
    PaletteGamma(const std::filesystem::path&,int adjustment);
    // Empty means use the source bytes. Bad/missing metadata never guesses at
    // index zero, changes alpha or changes the authoritative bloom catalogue.
    std::vector<unsigned char> image(int id,int width,int height,const unsigned char*) const;
private:
    struct Mask { unsigned width,height; std::uint64_t hash; std::vector<unsigned char> eligible; };
    int adjustment_;
    std::array<unsigned char,64> table_;
    std::map<int,Mask> masks_;
};
}
