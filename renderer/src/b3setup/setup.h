// setup.h -- B3 RTX's setup program (src/b3setup): puts the path traced game together on the player's own PC and starts it.
// No game code or game data comes with it: the port's program is downloaded from the port's own release page, the few
// pictures our effects need are made from the player's own disc image, and the rest (our renderer, Remix Plus, the remade
// assets) is our own release. This part has no window (main.cpp has it): the file list, the downloads, the unpacking.
#ifndef B3SETUP_SETUP_H
#define B3SETUP_SETUP_H

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace b3setup {
namespace fs = std::filesystem;

// One line of the release's file list (files.txt, tab separated): part, name, bytes, unpacked bytes, SHA-256, address.
// The address may be a plain name: the file lies beside the list. Lines starting with # are comments.
struct File {
    std::string part, name, sha256, url;
    std::uint64_t bytes = 0, unpacked = 0;
};
// The parts in the order they are unpacked: a later one may replace a file of an earlier one (our b3render.dll).
//   game      the port's Windows program, from its own release page (its zip holds one top folder, which is dropped)
//   runtime   Remix Plus      renderer  our b3render.dll, effects, settings
//   textures world tracks     the remade world (they need each other)
//   rooms cars                may be left out
bool parse_list(const std::string& text, std::vector<File>& out, std::string* why = nullptr);
bool optional_part(const std::string& part);

// The disc: "" when `disc` is the US version (SLUS-21050), else what is wrong with it, for the player.
std::string check_disc(const fs::path& disc);
// The four pictures our effects need (sun glare, rain, zoom blur), from the disc into <folder>/remix-shaders/burnout3-rtx.
std::string make_pictures(const fs::path& disc, const fs::path& folder);

// Unpacks a zip file into `folder` (`drop_top`: without its one top folder). Every name is checked (nothing outside the
// folder) and every file's CRC. "" when all went well.
std::string unzip(const fs::path& zip, const fs::path& folder, bool drop_top, const std::function<bool(std::uint64_t written)>& progress);
std::string sha256_file(const fs::path& f, const std::atomic<bool>* cancel, const std::function<void(std::uint64_t)>& progress = {});

struct Job {
    std::string list;                 // the file list: an https address or a file on this PC
    fs::path disc, folder;
    bool rooms = true, cars = true;
};
struct Progress {
    std::mutex m;
    std::string doing;                // a plain sentence
    std::string error;                // set: it stopped
    double done = 0;                  // 0 .. 1
    double speed = 0;                 // bytes a second of the running download, 0: none
    std::uint64_t left = 0;           // bytes still to download
    std::atomic<bool> cancel{false}, over{false}, ok{false};
};
// Everything; may be started again at any time: finished files are not downloaded twice, a broken download goes on.
void install(const Job& job, Progress& p);
// Whether a finished installation is in `folder` (its burnout3-rtx.txt says so and the program is there)
bool installed(const fs::path& folder);

// Whether the release has something new for this installation. kProgram: this program's own number; the list may name a newer one
// in a line "# program<tab>number" (a comment to older programs).
inline constexpr int kProgram = 2;
struct Update {
    bool known = false;               // the list was read
    bool program = false;             // a newer setup program is out
    std::uint64_t bytes = 0;          // to download, 0: nothing new
};
Update look_for_update(const std::string& list, const fs::path& folder, bool rooms, bool cars, const std::atomic<bool>* cancel);

// The player's own Burnout 3 port (burnout3-native), if there is one: where its saves are; empty: none found.
fs::path other_saves();
// The saves folder in what the player chose: the folder itself, or an installation or data folder of the port; empty: none in it
fs::path saves_in(const fs::path& chosen);
// Copies the saves from `from` into <folder>/saves. A save that is replaced goes to saves/backups first. Linux: the port's settings,
// controls and mods come along (on Windows both use the same ones). What was done, for the player; `ok` false: what went wrong.
std::string bring_saves(const fs::path& from, const fs::path& folder, bool& ok);

struct Launch {
    fs::path disc, folder;
    int width = 0, height = 0;        // 0: the port's own choice
    bool fullscreen = true;
};
// "" when the game started. Windows: native_play.exe itself; Linux: through umu-run (Proton).
std::string start_game(const Launch& l, std::intptr_t* process = nullptr);
// Linux: what is missing to run it, "" when nothing is
std::string check_system();

}  // namespace b3setup
#endif
