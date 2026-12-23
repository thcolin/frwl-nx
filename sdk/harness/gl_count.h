#pragma once
// GLCOUNT=1: every OpenGL call counted by function, and the time spent in them, a thread at a time. The renderer calls
// OpenGL through glapi's pointers: each is replaced by a function that counts and calls the one it had.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>
#include <vector>

#include "core/log.h"
#include "gl/gl_api.h"

namespace harness::glcount {

enum Fn : int {
#define GLCOUNT_ENUM(ret, name, params) k_##name,
    GL_FUNCTIONS(GLCOUNT_ENUM)
#undef GLCOUNT_ENUM
    kFns
};

inline uint64_t Now() { return uint64_t(std::chrono::steady_clock::now().time_since_epoch().count()); }  // ns

struct Counts {
    uint64_t n[kFns] = {};
    uint64_t ns = 0;       // in OpenGL
    uint64_t all_ns = 0;   // in the renderer, OpenGL included (whoever calls it adds this)
    uint64_t frames = 0, since = 0;
};
inline thread_local Counts t_counts;

template <int I, typename F>
struct Counted;
template <int I, typename R, typename... A>
struct Counted<I, R(APIENTRY*)(A...)> {
    static inline R(APIENTRY* real)(A...) = nullptr;
    static R APIENTRY Call(A... a) {
        Counts& c = t_counts;
        c.n[I]++;
        uint64_t t = Now();
        if constexpr (std::is_void_v<R>) {
            real(a...);
            c.ns += Now() - t;
        } else {
            R r = real(a...);
            c.ns += Now() - t;
            return r;
        }
    }
};

// after glapi::Load, which sets the pointers to the driver's own
inline void Install() {
#define GLCOUNT_WRAP(ret, name, params)                          \
    {                                                            \
        using C = Counted<k_##name, decltype(glapi::name)>;      \
        if (glapi::name != &C::Call) C::real = glapi::name;      \
        glapi::name = &C::Call;                                  \
    }
    GL_FUNCTIONS(GLCOUNT_WRAP)
#undef GLCOUNT_WRAP
}

// a frame ended on this thread; every 5 s a line with the calls a frame
inline void Frame(const char* who) {
    Counts& c = t_counts;
    uint64_t now = Now();
    if (!c.since) c = Counts{}, c.since = now;
    c.frames++;
    if (now - c.since < 5'000'000'000ull) return;
    static const char* const names[] = {
#define GLCOUNT_NAME(ret, name, params) #name,
        GL_FUNCTIONS(GLCOUNT_NAME)
#undef GLCOUNT_NAME
    };
    std::vector<int> order;
    uint64_t total = 0;
    for (int i = 0; i < kFns; i++) {
        total += c.n[i];
        if (c.n[i]) order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [&](int a, int b) { return c.n[a] > c.n[b]; });
    std::string line;
    double f = double(c.frames);
    for (int i : order) {
        char b[80];
        std::snprintf(b, sizeof b, " %s %.1f", names[i] + 2, double(c.n[i]) / f);
        line += b;
    }
    LOGI("glcount: %s, %.0f calls a frame, %.2f ms in OpenGL, %.2f ms outside it:%s", who, double(total) / f, double(c.ns) / f / 1e6,
         double(c.all_ns > c.ns ? c.all_ns - c.ns : 0) / f / 1e6, line.c_str());
    c = Counts{};
    c.since = now;
}

}  // namespace harness::glcount
