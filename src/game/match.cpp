#include "game/match.h"

#include <bit>

#include "kernel/kernel.h"

namespace {

constexpr uint32_t kMissions = 0x77F570;  // the missions, solo and multiplayer
constexpr uint32_t kMode = 0xA8;          // 1 multiplayer
constexpr uint32_t kFlags = 0xBC;         // bit 0: one is being played, set at 0xFF642
constexpr uint32_t kOptions = 0x77F708;   // what the multiplayer menus chose
constexpr uint32_t kCharacters = 0x550;   // the character of each port's player, -1 without one (0x1BAC50)

}  // namespace

namespace game {

unsigned MatchPorts() {
    const uint32_t missions = kernel::R32(kMissions), options = kernel::R32(kOptions);
    if (!missions || !options || kernel::R32(missions + kMode) != 1) return 0;
    unsigned ports = 0;
    for (uint32_t i = 0; i < 4; i++)
        if (int32_t(kernel::R32(options + kCharacters + 4 * i)) >= 0) ports |= 1u << i;
    return std::popcount(ports) > 1 ? ports : 0;
}

bool MatchPlayed() {
    const uint32_t missions = kernel::R32(kMissions);
    return missions && kernel::R32(missions + kMode) == 1 && (kernel::R32(missions + kFlags) & 1);
}

}  // namespace game
