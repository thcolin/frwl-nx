#include "switch/pads.h"

#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include "core/log.h"
#include "game/match.h"
#include "switch/nx_slots.h"

namespace sw::pads {

const HidNpadIdType kSlotIds[kSlots] = {HidNpadIdType_Handheld, HidNpadIdType_No1, HidNpadIdType_No2, HidNpadIdType_No3,
                                        HidNpadIdType_No4};

namespace {

static_assert(kSlots == NX_SRCS);
constexpr const char* kSlotNames[kSlots] = {"handheld", "No1", "No2", "No3", "No4"};
// Joy-Con that move to the console's rails change slots: a new slot waits this long during a game, so that the old one
// is off when it is given
constexpr uint64_t kSettleNs = 100'000'000;

std::mutex g_lock;
PadState g_pads[kSlots];

int Reach(const HidAnalogStickState& s) { return std::abs(s.x) + std::abs(s.y); }

// with g_lock held
void Assign(unsigned mask[NX_PADS]) {
    static unsigned own[NX_PADS] = {}, shown[NX_PADS] = {~0u};
    static uint64_t since[kSlots] = {};
    static unsigned held = 0;
    const uint64_t now = armTicksToNs(armGetSystemTick());
    unsigned on = 0, fresh = 0;
    for (int i = 0; i < kSlots; i++) {
        if (!hidGetNpadStyleSet(kSlotIds[i])) {
            since[i] = 0;
            continue;
        }
        on |= 1u << i;
        if (!since[i]) since[i] = now;
        if (now - since[i] < kSettleNs) fresh |= 1u << i;
    }
    const unsigned match = game::MatchPorts();
    if (match != held) {
        LOGI("pads: %s (ports %X)", match ? "places kept for the match" : "match over", match);
        held = match;
    }
    if (match) {
        for (unsigned o : own) fresh &= ~o;
        nx_match_players(on & ~fresh, match, own, mask);
    } else {
        nx_players(on, mask);
        std::memcpy(own, mask, sizeof own);
    }
    if (std::memcmp(mask, shown, sizeof shown)) {
        std::memcpy(shown, mask, sizeof shown);
        std::string line;
        for (int p = 0; p < NX_PADS; p++) {
            line += (p ? "; player " : "player ") + std::to_string(p + 1) + " =";
            if (!mask[p]) line += " none";
            for (int i = 0; i < kSlots; i++)
                if (mask[p] & (1u << i)) line += std::string(" ") + kSlotNames[i];
        }
        LOGI("pads: %s", line.c_str());
    }
}

}  // namespace

void Init() {
    padConfigureInput(NX_PADS, HidNpadStyleSet_NpadStandard);
    for (int i = 0; i < kSlots; i++) padInitialize(&g_pads[i], kSlotIds[i]);
}

unsigned Connected() {
    unsigned on = 0;
    for (int i = 0; i < kSlots; i++)
        if (hidGetNpadStyleSet(kSlotIds[i])) on |= 1u << i;
    return on;
}

unsigned Slots(int port) {
    if (port < 0 || port >= NX_PADS) return 0;
    std::lock_guard<std::mutex> lock(g_lock);
    unsigned mask[NX_PADS];
    Assign(mask);
    return mask[port];
}

bool Read(int port, uint64_t& buttons, HidAnalogStickState& left, HidAnalogStickState& right) {
    buttons = 0;
    left = right = {};
    if (port < 0 || port >= NX_PADS) return false;
    std::lock_guard<std::mutex> lock(g_lock);
    unsigned mask[NX_PADS];
    Assign(mask);
    for (int i = 0; i < kSlots; i++) {
        if (!(mask[port] & (1u << i))) continue;
        padUpdate(&g_pads[i]);
        buttons |= padGetButtons(&g_pads[i]);
        HidAnalogStickState l = padGetStickPos(&g_pads[i], 0), r = padGetStickPos(&g_pads[i], 1);
        if (Reach(l) > Reach(left)) left = l;
        if (Reach(r) > Reach(right)) right = r;
    }
    return mask[port] != 0;
}

void Any::Update() {
    if (!init_) {
        init_ = true;
        for (int i = 0; i < kSlots; i++) padInitialize(&pads_[i], kSlotIds[i]);
    }
    before_ = held_;
    held_ = 0;
    left_ = {};
    for (PadState& p : pads_) {
        padUpdate(&p);
        held_ |= padGetButtons(&p);
        HidAnalogStickState l = padGetStickPos(&p, 0);
        if (Reach(l) > Reach(left_)) left_ = l;
    }
}

bool Any::Together(uint64_t buttons) const {
    for (const PadState& p : pads_)
        if ((padGetButtons(&p) & buttons) == buttons) return true;
    return false;
}

}  // namespace sw::pads
