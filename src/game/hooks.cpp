// 007: From Russia With Love (Xbox, title 45410079) hooks for default.xbe.
// A strong definition replaces the recompiled function at that address.
#include <cstring>

#include "core/log.h"
#include "kernel/exports.h"
#include "xdk/hle.h"

// XGetFilePhysicalSortKey(HANDLE) -> ULONG. The XAPI body asks the kernel for the volume's file system and reads the
// starting sector or cluster out of the file object, which the host does not model. The key only orders reads by
// position on the disc, so every file gets the same one.
HLE_STDCALL(XGetFilePhysicalSortKey, 1) { return a[0] && a[0] != 0xFFFFFFFF ? 0 : 0xFFFFFFFF; }

// cdecl, reached from the Direct3D library's debug messages (0x5F30A0)
KERNEL_EXPORT(8, DbgPrint, 0) {
    LOGI("DbgPrint: %s", static_cast<const char*>(kernel::HostPtr(a[0])));
    return 0;
}

// EA's stream reader(reader): the next chunk of a 'STRM' ring, 0 when none is ready. It reads the bytes ready, then the
// next chunk, before it takes the stream's lock. The file thread (0x4CE70A) stores the first at 0x4CE7D0 and the second
// at 0x4CE7D8 under that lock: on another core, a reader between the two follows a pointer nothing has set yet. Passing
// through the lock once the bytes are seen waits for it. An empty reader is answered here: the recompiled body would
// read the bytes again without the lock.
X86_EXTERN_FUNC(__imp__sub_004CEE64);
X86_FUNC(sub_004CEE64) {
    constexpr uint32_t kStream = 0x4D525453;     // 'STRM'
    constexpr uint32_t kStreamLock = 0x04;
    constexpr uint32_t kBytesReady = 0x08;
    constexpr uint32_t kEnter = 0x4CFDD2, kLeave = 0x4CFDDD;  // the lock in ecx
    uint32_t reader = kernel::R32(ctx.esp + 4);
    uint32_t stream = reader ? kernel::R32(reader) : 0;
    if (reader && kernel::R32(stream) == kStream) {
        if (!kernel::R32(reader + kBytesReady)) {
            kernel::Return(ctx, 0, 0);
            return;
        }
        ctx.ecx = stream + kStreamLock;
        kernel::CallGuest(ctx, kEnter, {});
        kernel::CallGuest(ctx, kLeave, {});
    }
    __imp__sub_004CEE64(ctx, base);
}

// The boot's language screen (language.swf) focuses the row of text\\localetable.txt its script gets from GetLanguage:
// the current one, always the first, English, until SetLanguage. Before that, GetLanguage gives the row of the console's
// language; one the table does not have, or XC_LANGUAGE does not name, leaves the first.
namespace {
bool g_language_chosen = false;

uint32_t ConsoleLanguageRow() {
    constexpr uint32_t kTextManager = 0x77F718;
    constexpr uint32_t kLocaleTable = 0x0C;             // of the text manager
    constexpr uint32_t kRowCount = 0x04, kRows = 0x08;  // of the table, a row's first field its code
    constexpr uint32_t kRowBytes = 0x14;
    const char* code = kernel::g_language == 3 ? "de" : kernel::g_language == 4 ? "fr" : kernel::g_language == 5 ? "es"
                       : kernel::g_language == 6 ? "it" : nullptr;
    uint32_t manager = kernel::R32(kTextManager), table = manager ? kernel::R32(manager + kLocaleTable) : 0;
    if (!code || !table) return 0;
    for (uint32_t row = 0; row < kernel::R32(table + kRowCount); row++) {
        uint32_t text = kernel::R32(kernel::R32(table + kRows) + row * kRowBytes);
        if (text && !std::strcmp(static_cast<const char*>(kernel::HostPtr(text)), code)) return row;
    }
    return 0;
}
}  // namespace

// the script's GetLanguage()
X86_EXTERN_FUNC(__imp__sub_0001AEF2);
X86_FUNC(sub_0001AEF2) {
    constexpr uint32_t kScriptInteger = 0x2D68DD;  // cdecl(int): a script value
    uint32_t row = g_language_chosen ? 0 : ConsoleLanguageRow();
    if (row) kernel::Return(ctx, kernel::CallGuest(ctx, kScriptInteger, {row}), 0);
    else __imp__sub_0001AEF2(ctx, base);
}

// the script's SetLanguage(row)
X86_EXTERN_FUNC(__imp__sub_00016B40);
X86_FUNC(sub_00016B40) {
    g_language_chosen = true;
    __imp__sub_00016B40(ctx, base);
}
