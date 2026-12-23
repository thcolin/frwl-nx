// 007: From Russia With Love (Xbox, title 45410079) hooks for default.xbe.
// A strong definition replaces the recompiled function at that address.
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
