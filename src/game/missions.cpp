// Open missions: every mission can be chosen, for tests. The profile keeps what it has: a mission not played stays
// locked in it, and is again without the option.
#include "game/options.h"
#include "xdk/hle.h"

// a mission's state in the profile, thiscall(index): 0 locked, 1 unlocked, 2 complete. The missions map shows it and
// the flow starts no locked mission.
X86_EXTERN_FUNC(__imp__sub_000160E1);
X86_FUNC(sub_000160E1) {
    __imp__sub_000160E1(ctx, base);
    if (game::g_open_missions && !ctx.eax) ctx.eax = 1;
}
