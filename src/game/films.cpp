// Every film ends on a new press of A or Start, through the same path as its natural end. Looping menu backgrounds
// keep playing, as on the console: ending one only restarts it.
#include "game/films.h"

#include <atomic>

#include "xdk/hle.h"

namespace {

// film player, the object at [0x77F954]
constexpr uint32_t kFilmPlayer = 0x77F954;
constexpr uint32_t kFilmOpen = 0x04;       // its open film, cleared when it stops (0x362900)
constexpr uint32_t kFilmStopping = 0x22;   // byte, set by the film's stop 0x362B50; the update then ends the film
constexpr uint32_t kFilmStartTime = 0x98;  // clock at the film's first frame, written at 0x362EFF

// the play request the film came from, its "loop" attribute set by the flow and the menus' VideoPlay
constexpr uint32_t kFilmRequest = 0x827000;
constexpr uint32_t kRequestLoop = 0x28C;

constexpr int kPorts = 4;
constexpr uint16_t kPadStart = 0x10;
constexpr uint8_t kPadPressed = 0x20;  // analog button threshold

std::atomic<bool> g_film_seen{false};  // a film was updated: the player and its request are made
std::atomic<bool> g_skip_down[kPorts] = {};
std::atomic<bool> g_swallow[kPorts] = {};

bool Looping() {
    uint32_t request = kernel::R32(kFilmRequest);
    return request && kernel::R32(request + kRequestLoop) == 1;
}

bool FilmShown() {
    uint32_t player = g_film_seen ? kernel::R32(kFilmPlayer) : 0;
    return player && kernel::R32(player + kFilmOpen) && !Looping();
}

bool AnyDown(const input::Pad& pad) {
    bool down = pad.buttons != 0;
    for (uint8_t v : pad.analog) down |= v > kPadPressed;
    return down;
}

bool SkipDown() {
    bool down = false;
    for (int port = 0; port < kPorts; port++) {
        input::Poll(port);  // through FilmPad
        down |= g_skip_down[port];
    }
    return down;
}

// a press counts only after the buttons were let go during this film, so the press that started it does not end it
bool SkipPressed(uint32_t film_start) {
    static uint32_t s_film = 0;
    static bool s_armed = false;
    if (film_start != s_film) {
        s_film = film_start;
        s_armed = false;
    }
    bool down = SkipDown(), skip = down && s_armed;
    s_armed = !down;
    return skip;
}

}  // namespace

namespace game {

void FilmPad(int port, input::Pad& pad) {
    if (port < 0 || port >= kPorts) return;
    g_skip_down[port] = pad.analog[0] > kPadPressed || (pad.buttons & kPadStart);
    if (FilmShown()) g_swallow[port] = true;
    else if (!AnyDown(pad)) g_swallow[port] = false;
    if (!g_swallow[port]) return;
    pad.buttons = 0;
    for (uint8_t& v : pad.analog) v = 0;
}

}  // namespace game

// film update, thiscall on the film player, once a frame while a film plays
X86_EXTERN_FUNC(__imp__sub_00362C80);
X86_FUNC(sub_00362C80) {
    g_film_seen = true;
    if (SkipPressed(kernel::R32(ctx.ecx + kFilmStartTime)) && !Looping()) kernel::G<uint8_t>(ctx.ecx + kFilmStopping) = 1;
    __imp__sub_00362C80(ctx, base);
}
