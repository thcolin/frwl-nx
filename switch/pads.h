#pragma once
#include <switch.h>

// The Switch's controllers as the Xbox's four. Horizon gives a controller that wakes up the lowest free number, so a
// second pair of Joy-Con beside a console played in handheld is No1, not No2. Hence, outside a match: player 1 is the
// handheld Joy-Con and No1 together, player 2 is No2, and when nothing is in No2 the handheld Joy-Con and No1 are two
// players. No3 and No4 are one more player each. Players follow each other with no gap, so one controller alone is
// always player 1. During a split-screen game a player whose controller goes off keeps their place: their port is unplugged, the
// others stay, and it comes back to the same port (nx_slots.h, tools/test/nx_slots_test.c).
namespace sw::pads {

constexpr int kSlots = 5;  // handheld, No1, No2, No3, No4: bit n of the masks below
extern const HidNpadIdType kSlotIds[kSlots];

void Init();
// the slots that hold a controller now
unsigned Connected();
// the slots of the player on that port, 0 without one. Any thread
unsigned Slots(int port);
// that player's buttons and sticks, those of both controllers when there are two; false without one. Any thread
bool Read(int port, uint64_t& buttons, HidAnalogStickState& left, HidAnalogStickState& right);

// every controller's buttons and the left stick moved the most, for the port's own screens. One per thread
class Any {
public:
    void Update();
    uint64_t Held() const { return held_; }
    uint64_t Down() const { return held_ & ~before_; }
    // all of these held on one controller: two players' buttons together are not a combination
    bool Together(uint64_t buttons) const;
    HidAnalogStickState Left() const { return left_; }

private:
    PadState pads_[kSlots] = {};
    bool init_ = false;
    uint64_t held_ = 0, before_ = 0;
    HidAnalogStickState left_ = {};
};

}  // namespace sw::pads
