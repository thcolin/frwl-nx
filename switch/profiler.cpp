// The console has no profiler, and an emulator's costs are not the console's. A thread above every other one wakes
// every millisecond, pauses each profiled thread (svcSetThreadActivity), reads its pc, its lr and the return addresses
// up its x29 chain (svcGetThreadContext3), and lets it run again. The renderer's thread ("render") is always sampled,
// the game's threads ("guest ...") while they use over 10% of a core, decided again every 100 ms. The samples go to
// logs/prof.bin every 10 s; the log names each slot by its thread. After nightfire-nx's src/platform_switch.c.
#include "switch/profiler.h"

#include <switch.h>

#include <pthread.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "core/log.h"
#include "kernel/kernel.h"

extern "C" char _start;  // the module's first byte: ELF address 0

namespace sw {

namespace {

constexpr int kThreads = 48, kFrames = 13;
constexpr uint32_t kSamples = 60000, kNowhere = 0xFFFFFFFF;
constexpr int kPriority = 0x2A;  // above every other thread of the port, so it samples on time
constexpr const char* kFile = "logs/prof.bin";

// as tools/prof_report.py reads them: code addresses are offsets into the module, ELF addresses
struct Sample {
    uint16_t slot, when;  // when: 10 ms steps since the start, round after 655 s
    uint32_t pc, lr, ret[kFrames];
};
static_assert(sizeof(Sample) == 64);

struct Slot {
    Handle handle = 0;
    bool always = false;
    char name[24] = {};
};
Slot g_slots[kThreads];
std::atomic<int> g_slot_count{0};

// every host thread as it is named, on that thread
void Named(const char* name) {
    bool render = !std::strcmp(name, "render");
    if (!render && std::strncmp(name, "guest ", 6)) return;
    static std::atomic<int> next{0};
    int i = next.fetch_add(1);
    if (i >= kThreads) return;
    g_slots[i].always = render;
    std::snprintf(g_slots[i].name, sizeof g_slots[i].name, "%s", name);
    LOGI("profiler: slot %d is %s", i, name);
    __atomic_store_n(&g_slots[i].handle, threadGetCurHandle(), __ATOMIC_RELEASE);
    int seen = g_slot_count.load();
    while (seen < i + 1 && !g_slot_count.compare_exchange_weak(seen, i + 1)) {}
}

uint32_t Offset(uint64_t a) {
    uint64_t base = uintptr_t(&_start);
    return a >= base && a - base < kNowhere ? uint32_t(a - base) : kNowhere;
}

uint64_t Ticks(Handle h) {
    u64 t = 0;
    if (R_FAILED(svcGetInfo(&t, InfoType_ThreadTickCount, h, u64(-1)))) svcGetInfo(&t, InfoType_ThreadTickCountDeprecated, h, u64(-1));
    return t;
}

// the thread is paused and its stack is this process's memory: the chain is read within the stack's own mapping
void Walk(uint64_t fp, uint32_t (&ret)[kFrames]) {
    MemoryInfo mi = {};
    u32 page = 0;
    if ((fp & 7) || R_FAILED(svcQueryMemory(&mi, &page, fp)) || !(mi.perm & Perm_R)) return;
    uint64_t lo = mi.addr, hi = mi.addr + mi.size;
    for (int k = 0; k < kFrames && fp >= lo && fp + 16 <= hi && !(fp & 7); k++) {
        const uint64_t* frame = reinterpret_cast<const uint64_t*>(fp);
        ret[k] = Offset(frame[1]);
        if (frame[0] <= fp) break;
        fp = frame[0];
    }
}

void* Loop(void*) {
    kernel::NameHostThread("watch");  // core 2, away from the two threads it measures
    svcSetThreadPriority(CUR_THREAD_HANDLE, kPriority);
    std::unique_ptr<Sample[]> samples(new Sample[kSamples]);
    uint32_t count = 0;
    uint64_t last_ticks[kThreads] = {};
    bool busy[kThreads] = {};
    const uint64_t freq = armGetSystemTickFreq(), start = armGetSystemTick();
    uint64_t listed = start, written = start;
    std::remove(kFile);
    for (;;) {
        svcSleepThread(1'000'000);
        uint64_t now = armGetSystemTick();
        int n = g_slot_count.load();
        if (now - listed > freq / 10) {
            for (int i = 0; i < n; i++) {
                Handle h = __atomic_load_n(&g_slots[i].handle, __ATOMIC_ACQUIRE);
                uint64_t t = h ? Ticks(h) : 0;  // counted at 19.2 MHz, as the system tick
                busy[i] = h && (g_slots[i].always || (t > last_ticks[i] && (t - last_ticks[i]) * 10 > now - listed));
                last_ticks[i] = t;
            }
            listed = now;
        }
        for (int i = 0; i < n && count < kSamples; i++) {
            // a thread that ended since: its handle is closed and the call fails
            if (!busy[i] || R_FAILED(svcSetThreadActivity(g_slots[i].handle, ThreadActivity_Paused))) continue;
            ThreadContext ctx;
            if (R_SUCCEEDED(svcGetThreadContext3(&ctx, g_slots[i].handle))) {
                Sample& s = samples[count++];
                s.slot = uint16_t(i);
                s.when = uint16_t((now - start) / (freq / 100));
                s.pc = Offset(ctx.pc.x);
                s.lr = Offset(ctx.lr);
                std::memset(s.ret, 0xFF, sizeof s.ret);
                Walk(ctx.fp, s.ret);
            }
            svcSetThreadActivity(g_slots[i].handle, ThreadActivity_Runnable);
        }
        if (now - written > freq * 10 || count == kSamples) {
            FILE* f = std::fopen(kFile, "ab");
            bool ok = f && std::fwrite(samples.get(), sizeof(Sample), count, f) == count;
            if (f) ok = std::fclose(f) == 0 && ok;
            LOGI("profiler: %u samples to %s%s", count, kFile, ok ? "" : " (not written)");
            count = 0;
            written = armGetSystemTick();
        }
    }
    return nullptr;
}

}  // namespace

void StartProfiler() {
    kernel::g_thread_named = Named;
    pthread_t th;
    if (pthread_create(&th, nullptr, Loop, nullptr) != 0) {
        LOGW("profiler: its thread could not start");
        return;
    }
    pthread_detach(th);
    LOGI("profiler: the renderer's and the game's threads sampled at 1 kHz into %s", kFile);
}

}  // namespace sw
