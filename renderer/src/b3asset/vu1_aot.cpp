// The VU1 particle program as C++ (perfparticles; src/b3asset/vu1_aot_rt.h): the committed generated file
// (tools/render/vu1_aot.py, `make vu1-aot`), compiled from here so every build that compiles src/b3asset/*.cpp has it
// (make, tools/render/build_win.sh, tools/mac). Only the renderer links it, beside the interpreter (vu1.cpp) and the
// particle layer (particleshade.cpp); the launcher and the mod tool leave the three out.
#ifdef B3_US_DISC_ONLY   // B3 RTX's renderer: nothing generated from the game is in it; the interpreter runs the program from the player's disc
#include "vu1_aot_rt.h"
namespace b3asset::vu1aot {
const Program* programs(unsigned* n) { *n = 0; return nullptr; }
}  // namespace b3asset::vu1aot
#else
#include "../../gen/render/vu1_aot_gen.cpp"
#endif
