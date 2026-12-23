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
