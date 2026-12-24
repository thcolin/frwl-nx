#include "switch/rumble.h"

#include <switch.h>

#include <algorithm>
#include <atomic>
#include <cmath>

#include "core/log.h"
#include "switch/pads.h"
#include "switch/settings.h"

namespace sw::rumble {

namespace {

// a rumble the game leaves on unchanged this long dies away over kFadeMs: no controller left shaking on its own
constexpr uint64_t kHoldMs = 2000, kFadeMs = 600;
// a value is sent again this often while it is not 0, in case the controller let it drop
constexpr uint64_t kResendMs = 250;
// the HD rumble's bands for the Xbox's two motors
constexpr float kLowHz = 160.0f, kHighHz = 320.0f;

uint64_t NowMs() { return armTicksToNs(armGetSystemTick()) / 1000000; }

// one player's rumble. The game's last request: the Xbox's left motor (heavy, low) in the high half, the right (light,
// high) in the low
struct Player {
    std::atomic<uint32_t> want{0};
    std::atomic<uint64_t> changed{0};  // when it last changed, ms
    // main thread: what its controllers were last told, and which they were
    float low = 0, high = 0;
    uint64_t sent_at = 0;
    unsigned slots = 0;
};
Player g_players[4];

// a slot's motors, taken again when another kind of controller comes to it
struct Motors {
    uint32_t style = 0;
    int count = 0;
    HidVibrationDeviceHandle handles[2];
};
Motors g_motors[pads::kSlots];

float Strength(Rumble r) {
    switch (r) {
        case Rumble::Low: return 0.25f;
        case Rumble::Medium: return 0.45f;
        case Rumble::High: return 0.7f;
        default: return 0.0f;
    }
}

Motors& MotorsOf(int slot) {
    Motors& m = g_motors[slot];
    const uint32_t styles = hidGetNpadStyleSet(pads::kSlotIds[slot]);
    uint32_t style = 0;
    for (uint32_t s : {HidNpadStyleTag_NpadHandheld, HidNpadStyleTag_NpadFullKey, HidNpadStyleTag_NpadJoyDual,
                       HidNpadStyleTag_NpadJoyLeft, HidNpadStyleTag_NpadJoyRight})
        if (!style && (styles & s)) style = s;
    if (style != m.style) {
        m.style = style;
        const int n = style & (HidNpadStyleTag_NpadJoyLeft | HidNpadStyleTag_NpadJoyRight) ? 1 : 2;
        const bool ok = style && R_SUCCEEDED(hidInitializeVibrationDevices(m.handles, n, pads::kSlotIds[slot], HidNpadStyleTag(style)));
        m.count = ok ? n : 0;
        LOGI("rumble: slot %d, controller kind %X, %d motors", slot, style, m.count);
    }
    return m;
}

void Send(unsigned slots, float low, float high) {
    HidVibrationValue v[2];
    for (HidVibrationValue& x : v) x = {low, kLowHz, high, kHighHz};
    for (int i = 0; i < pads::kSlots; i++) {
        if (!(slots & (1u << i))) continue;
        Motors& m = MotorsOf(i);
        if (m.count) hidSendVibrationValues(m.handles, v, m.count);
    }
}

}  // namespace

void Set(int port, uint16_t left, uint16_t right) {
    if (port < 0 || port >= 4) return;
    uint32_t v = uint32_t(left) << 16 | right;
    Player& p = g_players[port];
    if (p.want.exchange(v, std::memory_order_relaxed) != v) p.changed.store(NowMs(), std::memory_order_relaxed);
}

void Update(bool quiet) {
    const uint64_t now = NowMs();
    const float k = quiet ? 0.0f : Strength(CurrentSettings().rumble);
    for (int port = 0; port < 4; port++) {
        Player& p = g_players[port];
        uint32_t want = p.want.load(std::memory_order_relaxed);
        float low = k * float(want >> 16) / 65535.0f, high = k * float(want & 0xFFFF) / 65535.0f;
        // left on: held kHoldMs, then down to nothing
        uint64_t held = now - p.changed.load(std::memory_order_relaxed);
        if (want && held > kHoldMs) {
            float f = 1.0f - std::min(1.0f, float(held - kHoldMs) / float(kFadeMs));
            low *= f;
            high *= f;
        }
        // to a 64th, so a changing request does not send every frame for nothing
        low = std::round(low * 64.0f) / 64.0f;
        high = std::round(high * 64.0f) / 64.0f;
        const bool zero = low == 0 && high == 0, was_zero = p.low == 0 && p.high == 0;
        if (zero && was_zero) continue;
        // a controller that changes player is stopped: it would keep what its former player was given
        const unsigned slots = pads::Slots(port);
        if (unsigned gone = p.slots & ~slots) Send(gone, 0, 0);
        if (low != p.low || high != p.high || slots != p.slots || (!zero && now - p.sent_at >= kResendMs)) {
            Send(slots, low, high);
            p.low = low;
            p.high = high;
            p.slots = slots;
            p.sent_at = now;
        }
    }
}

void Stop() {
    for (Player& p : g_players) {
        p.want.store(0, std::memory_order_relaxed);
        if (p.low != 0 || p.high != 0) Send(p.slots, 0, 0);
    }
}

}  // namespace sw::rumble
