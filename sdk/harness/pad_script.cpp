// the pads from a script, then GameInfo::pad as on Windows. PADS=n: controllers on ports 1 to n (default 1)
// SCRIPT file: lines of "frame buttons [frames held]", held 8 frames by default, # comments; buttons joined by +:
// UP DOWN LEFT RIGHT START BACK A B X Y BLACK WHITE LT RT LTHUMB RTHUMB, LS LSD LSL LSR (left stick up, down, left,
// right), RS RSD RSL RSR (the right stick), UNPLUG (no controller on that port for that long). P2- to P4- in front:
// that controller's, player 1's without it. COMPLETE ends the mission as the level's own message does (0xFF320), WIDE and NARROW
// choose 16:9 or 4:3, as WIDE=1 does for the start
// cmd in the run folder: lines of "buttons [frames held]" pressed once from the frame they are read, then removed.
// Write it under another name and rename it, or half of it may be read
#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

#include "app/app.h"
#include "core/input.h"
#include "core/log.h"
#include "game/options.h"
#include "harness.h"
#include "kernel/kernel.h"

namespace input {

namespace {

struct Press {
    double at;
    int port;
    std::string buttons;
    double len;
};

std::atomic<bool> g_complete{false};

// on the game's own thread, once a press
void CompleteMission(bool pressed) {
    static bool done = false;
    if (!pressed) done = false;
    if (!pressed || done || !kernel::Current()) return;
    done = true;
    constexpr uint32_t kMissions = 0x77F570, kComplete = 0x14FE8;  // thiscall on the missions' object, 0xFEA90
    X86Context& ctx = kernel::CurrentContext();
    const uint32_t ecx = ctx.ecx;
    ctx.ecx = kernel::R32(kMissions);
    LOGI("harness: mission completed");
    kernel::CallGuest(ctx, kComplete, nullptr, 0);
    ctx.ecx = ecx;
}

Press MakePress(double at, const char* buttons, double len) {
    int port = 0;
    if (buttons[0] == 'P' && buttons[1] >= '1' && buttons[1] <= '4' && buttons[2] == '-') {
        port = buttons[1] - '1';
        buttons += 3;
    }
    return {at, port, buttons, len};
}

std::vector<Press> LoadScript() {
    std::vector<Press> v;
    const char* p = std::getenv("SCRIPT");
    if (FILE* f = p ? std::fopen(p, "r") : nullptr) {
        char line[160];
        while (std::fgets(line, sizeof line, f)) {
            char b[64];
            double t, len = 8;
            if (line[0] != '#' && std::sscanf(line, "%lf %63s %lf", &t, b, &len) >= 2) v.push_back(MakePress(t, b, len));
        }
        std::fclose(f);
        LOGI("harness: pad script %s, %zu presses", p, v.size());
    }
    return v;
}

void Apply(const std::string& s, Pad& p) {
    size_t at = 0;
    while (at <= s.size()) {
        size_t e = s.find('+', at);
        if (e == std::string::npos) e = s.size();
        std::string b = s.substr(at, e - at);
        at = e + 1;
        if (b == "UP") p.buttons |= 1;
        else if (b == "DOWN") p.buttons |= 2;
        else if (b == "LEFT") p.buttons |= 4;
        else if (b == "RIGHT") p.buttons |= 8;
        else if (b == "START") p.buttons |= 16;
        else if (b == "BACK") p.buttons |= 32;
        else if (b == "A") p.analog[0] = 255;
        else if (b == "B") p.analog[1] = 255;
        else if (b == "X") p.analog[2] = 255;
        else if (b == "Y") p.analog[3] = 255;
        else if (b == "LT") p.analog[6] = 255;
        else if (b == "RT") p.analog[7] = 255;
        else if (b == "LS") p.ly = 32767;
        else if (b == "LSD") p.ly = -32767;
        else if (b == "LSL") p.lx = -32767;
        else if (b == "LSR") p.lx = 32767;
        else if (b == "RS") p.ry = 32767;
        else if (b == "RSD") p.ry = -32767;
        else if (b == "RSL") p.rx = -32767;
        else if (b == "RSR") p.rx = 32767;
        else if (b == "BLACK") p.analog[4] = 255;
        else if (b == "WHITE") p.analog[5] = 255;
        else if (b == "LTHUMB") p.buttons |= 64;
        else if (b == "RTHUMB") p.buttons |= 128;
        else if (b == "UNPLUG") p.connected = false;
        else if (b == "COMPLETE") g_complete = true;
        else if (b == "WIDE") game::g_wide = true;
        else if (b == "NARROW") game::g_wide = false;
    }
}

}  // namespace

Pad Poll(int port) {
    static const std::vector<Press> script = LoadScript();
    static const long pads = harness::Env("PADS", 1);
    static std::vector<Press> live;
    static std::mutex lock;  // the game's thread and the runtime's port poller
    Pad p;
    p.connected = port < pads;
    if (p.connected) {
        std::lock_guard<std::mutex> hold(lock);
        double t = double(harness::g_frames.load());
        std::string cmd = (app::ExeDir() / "cmd").string();
        if (FILE* f = std::fopen(cmd.c_str(), "r")) {
            char line[160];
            while (std::fgets(line, sizeof line, f)) {
                char b[64];
                double len = 3;
                if (std::sscanf(line, "%63s %lf", b, &len) >= 1) live.push_back(MakePress(t, b, len));
            }
            std::fclose(f);
            std::remove(cmd.c_str());
        }
        std::erase_if(live, [t](const Press& s) { return t > s.at + s.len; });
        for (const std::vector<Press>* list : {&script, static_cast<const std::vector<Press>*>(&live)})
            for (const Press& s : *list)
                if (s.port == port && t >= s.at && t <= s.at + s.len) Apply(s.buttons, p);
        if (!p.connected) p = {};
    }
    if (port == 0) CompleteMission(g_complete.exchange(false));
    if (app::kGame.pad) app::kGame.pad(port, p);
    return p;
}

// RUMBLELOG=1: every change of the rumble the game asks for, with the frame
void Rumble(int port, uint16_t left, uint16_t right) {
    if (app::kGame.rumble) app::kGame.rumble(port, left, right);
    static const bool log = std::getenv("RUMBLELOG") != nullptr;
    static uint32_t last[4] = {};
    if (port < 0 || port > 3) return;
    uint32_t v = uint32_t(left) << 16 | right;
    if (log && v != last[port]) LOGI("rumble: frame %llu port %d left %u right %u", (unsigned long long)harness::g_frames, port, left, right);
    last[port] = v;
}

}  // namespace input
