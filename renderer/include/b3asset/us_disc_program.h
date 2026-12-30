// us_disc_program.h -- the game program of the US disc (SLUS_210.50) and nothing else: Program and load() of
// b3asset/usprogram.h for programs that take only that disc (B3 RTX's renderer and launcher, B3_US_DISC_ONLY). It needs none of
// the generated recipes (gen/usprogram) that make the US image from another release's program.
#ifndef B3ASSET_US_DISC_PROGRAM_H
#define B3ASSET_US_DISC_PROGRAM_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "b3asset/disc_release.h"
#include "b3asset/discfs.h"
#include "b3port/game_program.h"

namespace b3asset::usprogram {

struct Program {
    std::vector<std::uint8_t> elf;   // the program as it is on the disc
    std::string from;                // the file it came from
    bool rebuilt = false;            // never here
};

// The US disc's program, a retail one or a known variant of it (b3port/game_program.h). False (why) otherwise.
inline bool load(const std::filesystem::path& disc, Program& out, std::string* why = nullptr) {
    out = Program{};
    std::filesystem::path p;
    std::vector<std::uint8_t> d;
    if (program_on(disc, &p) != kUsName) { if (why) *why = "no SLUS_210.50 in " + disc.string(); return false; }
    if (!disc::read_file(p, d) || d.empty()) { if (why) *why = "cannot read " + p.string(); return false; }
    std::uint64_t h = 0xcbf29ce484222325ull;   // FNV-1a 64
    for (const std::uint8_t b : d) { h ^= b; h *= 0x100000001b3ull; }
    if (!b3port::known_program(d.size(), h)) { if (why) *why = p.filename().string() + " is not the retail US program (SLUS-21050)"; return false; }
    out.elf = std::move(d);
    out.from = kUsName;
    return true;
}

}  // namespace b3asset::usprogram

#endif
