#pragma once
#include <cstdlib>

// The port's options for the game, set before the title runs: by the Switch's settings, or the test build's environment
namespace game {

// the boot's logos and legal screen never start (intros.cpp)
inline bool g_skip_intros = std::getenv("SKIP_INTROS") != nullptr;
// every mission can be chosen on the missions map (missions.cpp)
inline bool g_open_missions = std::getenv("OPEN_MISSIONS") != nullptr;

}  // namespace game
