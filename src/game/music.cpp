// EA's music library (PATH) keeps a call out while another is in it with a count (0x844EDC) that 0x4C3839 raises and
// each function lowers at its end, neither in one step. On the console's one core that is enough. On several, the
// sound thread's update and the game's thread lose each other's changes: the count never comes back to 0 and the
// library refuses every call from then on, or both are inside and one clears the current project (0x844EF0) while the
// other reads through it, at guest address 0x44. Each function that counts itself in now takes the sound library's own
// lock, which the tracks take too: a lock of the port's own would wait for that one the other way round.
#include "xdk/hle.h"

namespace {

// cdecl(), a mutex: the thread that has it can take it again
constexpr uint32_t kSoundLock = 0x30DD17;
constexpr uint32_t kSoundUnlock = 0x30DD25;

}  // namespace

#define ALONE(address)                             \
    X86_EXTERN_FUNC(__imp__sub_##address);         \
    X86_FUNC(sub_##address) {                      \
        kernel::CallGuest(ctx, kSoundLock, {});    \
        __imp__sub_##address(ctx, base);           \
        kernel::CallGuest(ctx, kSoundUnlock, {});  \
    }

// every function that calls 0x4C3839
ALONE(004C386A)
ALONE(004C3900)
ALONE(004C39E7)
ALONE(004C3B05)
ALONE(004C3B70)
ALONE(004C3BD7)
ALONE(004C4701)
ALONE(004C477C)
ALONE(004C492A)
ALONE(004C4C6F)
ALONE(004C4F8D)
ALONE(004C51C6)
ALONE(004C5426)
ALONE(004C5756)
ALONE(004C588A)
ALONE(004C5913)
ALONE(004C596C)
ALONE(004C5A01)
ALONE(004C60C7)
ALONE(004C61A7)
ALONE(004C6286)
ALONE(004C62E1)
ALONE(004C6415)
ALONE(004C64A2)
ALONE(004C650C)
ALONE(004C68CA)
ALONE(004C87E8)
ALONE(004CA6E3)
ALONE(004CAE25)
ALONE(004CAE63)
