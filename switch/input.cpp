// The Switch's controllers as the console's, one a port (switch/pads). Face buttons go by letter by default, as the game's
// prompts show them: Xbox A is the Switch's A. The debug menu's Buttons setting maps them by position instead: Xbox A
// (bottom) is the Switch's B, Xbox B (right) is A, Xbox X (left) is Y, Xbox Y (top) is X. L and R are the Xbox's white
// and black buttons, ZL and ZR the triggers, + is Start and - is Back. The debug menu's combination (ZL + ZR + -) and
// the menu itself don't reach the game. The game's rumble goes to switch/rumble.
#include <switch.h>

#include "app/app.h"
#include "core/input.h"
#include "switch/menu.h"
#include "switch/pads.h"
#include "switch/rumble.h"
#include "switch/state.h"

namespace input {

void Init() {}

Pad Poll(int port) {
    Pad p;
    uint64_t b;
    HidAnalogStickState l, r;
    p.connected = sw::pads::Read(port, b, l, r);
    if (p.connected) {
        // the debug menu's: nothing for the game while it is open, and not the - of its combination
        if (sw::menu::Blocking()) {
            if (app::kGame.pad) app::kGame.pad(port, p);
            return p;
        }
        if ((b & HidNpadButton_ZL) && (b & HidNpadButton_ZR)) b &= ~uint64_t(HidNpadButton_Minus);
        if (b & HidNpadButton_Up) p.buttons |= 1;
        if (b & HidNpadButton_Down) p.buttons |= 2;
        if (b & HidNpadButton_Left) p.buttons |= 4;
        if (b & HidNpadButton_Right) p.buttons |= 8;
        if (b & HidNpadButton_Plus) p.buttons |= 16;
        if (b & HidNpadButton_Minus) p.buttons |= 32;
        if (b & HidNpadButton_StickL) p.buttons |= 64;
        if (b & HidNpadButton_StickR) p.buttons |= 128;
        auto press = [&](int i, uint64_t mask) { p.analog[i] = (b & mask) ? 255 : 0; };
        const bool letters = sw::g_buttons.load(std::memory_order_relaxed) == 1;
        press(0, letters ? HidNpadButton_A : HidNpadButton_B);  // Xbox A
        press(1, letters ? HidNpadButton_B : HidNpadButton_A);  // Xbox B
        press(2, letters ? HidNpadButton_X : HidNpadButton_Y);  // Xbox X
        press(3, letters ? HidNpadButton_Y : HidNpadButton_X);  // Xbox Y
        press(4, HidNpadButton_R);   // black
        press(5, HidNpadButton_L);   // white
        press(6, HidNpadButton_ZL);  // left trigger
        press(7, HidNpadButton_ZR);  // right trigger
        auto clamp = [](int v) { return int16_t(v > 32767 ? 32767 : v < -32767 ? -32767 : v); };
        p.lx = clamp(l.x);
        p.ly = clamp(l.y);
        p.rx = clamp(r.x);
        p.ry = clamp(r.y);
    }
    if (app::kGame.pad) app::kGame.pad(port, p);
    return p;
}

void Rumble(int port, uint16_t left, uint16_t right) {
    if (app::kGame.rumble) app::kGame.rumble(port, left, right);
    sw::rumble::Set(port, left, right);
}

}  // namespace input
