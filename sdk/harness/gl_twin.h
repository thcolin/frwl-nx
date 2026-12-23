#pragma once
// Two GL renderers side by side in one run, to prove that a change to the renderer changes no pixel: the one being
// worked on and the same file from an earlier commit (tools/test/twin.sh builds it), each on a thread and a GL context
// of its own, given the same draws at the same time. Before every frame is shown, each target of one is compared with
// the other's, colour and depth. Without RT the game waits for both, so they read the same guest memory. RT=1 also puts
// State::changed (gpu/state.h) to the test, which only the render thread fills in. But the game then writes a movie's
// next picture while they read this one, and they differ: start after the movie (TWINFROM).
// TWINFROM=f: nothing is drawn before frame f (GL_RASTERIZER_DISCARD), to get there sooner
// TWINDRAW=f: in frame f the targets are compared after every draw, to name the first one that differs
// TWINSEED=n: the worked on renderer gets one wrong pixel in frame n, to see the comparison find it
#include <atomic>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "gl/gl_backend.h"
#include "gl_count.h"
#include "gpu/shaders.h"
#include "harness.h"
#include "kernel/kernel.h"

namespace harness {

struct TwinTarget {
    uint32_t data, gw, gh, w, h;
    bool depth;
    GLuint tex;
};

// each renderer's, from the files tools/test/twin.sh writes
void NewTargets(gpu::Backend* b, std::map<uint64_t, TwinTarget>& out);
void OldTargets(gpu::Backend* b, std::map<uint64_t, TwinTarget>& out);
std::unique_ptr<gpu::Backend> CreateOldBackend(glr::Host* host);

class TwinBackend final : public gpu::Backend {
public:
    TwinBackend(std::unique_ptr<gpu::Backend> now, std::unique_ptr<gpu::Backend> old) : new_(std::move(now)), old_(std::move(old)) {
        std::thread([this] {
            for (uint32_t seen = 0;;) {
                posted_.wait(seen);
                seen = posted_.load();
                Time([&] { (*job_)(old_.get()); });
                done_.store(seen);
                done_.notify_one();
            }
        }).detach();
    }
    bool Init(uint32_t w, uint32_t h) override {
        // one after the other: both load glapi's pointers
        bool ok = new_->Init(w, h), other = false;
        Post([&](gpu::Backend* b) { other = b->Init(w, h); });
        Wait();
        return ok && other;
    }
    void Clear(const gpu::State& s, uint32_t n, const uint8_t* rects, uint32_t flags, uint32_t color, float z, uint32_t stencil) override {
        Both([&](gpu::Backend* b) { b->Clear(s, n, rects, flags, color, z, stencil); });
    }
    void Draw(const gpu::State& s, uint32_t prim, uint32_t start, uint32_t count, const uint8_t* indices) override {
        Skip();
        // a vertex program's hash is kept in the shader, which both would write
        if (s.vs && !s.vs->hash) const_cast<gpu::VertexShader&>(*s.vs).hash = gpu::Hash(s.vs->program.data(), s.vs->program.size() * 4) | 1;
        Both([&](gpu::Backend* b) { b->Draw(s, prim, start, count, indices); });
        draws_++;
        frame_draws_++;
        static const long each = Env("TWINDRAW", -1);
        if (long(frame_) == each && !found_draw_ && Compare("draw")) found_draw_ = true;
    }
    void Copy(const gpu::Surface& src, const gpu::Surface& dst, uint32_t n, uint32_t rects, uint32_t points) override {
        InTurn([&](gpu::Backend* b) { b->Copy(src, dst, n, rects, points); });
    }
    void Present(const gpu::Surface& front) override {
        static const long seed = Env("TWINSEED", -1);
        if (long(frame_) == seed) Spoil();
        if (from_ <= long(frame_)) {
            compared_++;
            if (Compare("frame")) different_++;
        }
        Both([&](gpu::Backend* b) { b->Present(front); });
        glcount::Frame("new");
        Post([](gpu::Backend*) { glcount::Frame("old"); });
        Wait();
        frame_++;
        frame_draws_ = 0;
        if (compared_ && compared_ % 100 == 0)
            LOGI("twin: %llu frames compared, %llu draws, %llu targets, %llu frames with a difference", (unsigned long long)compared_,
                 (unsigned long long)draws_, (unsigned long long)targets_compared_, (unsigned long long)different_);
    }
    void Sync(uint32_t data, uint32_t size) override {
        InTurn([&](gpu::Backend* b) { b->Sync(data, size); });
    }
    void SyncLate(uint32_t data) override {
        InTurn([&](gpu::Backend* b) { b->SyncLate(data); });
    }
    void Flush() override {
        Both([](gpu::Backend* b) { b->Flush(); });
    }
    void SetGamma(const uint8_t* ramp) override {
        Both([&](gpu::Backend* b) { b->SetGamma(ramp); });
    }
    void SetSwapInterval(uint32_t blanks) override {
        Both([&](gpu::Backend* b) { b->SetSwapInterval(blanks); });
    }
    void ClearReport() override {
        Both([](gpu::Backend* b) { b->ClearReport(); });
    }
    void GetReport(uint32_t r) override {
        uint32_t count[2] = {};
        int i = 0;
        InTurn([&](gpu::Backend* b) {
            b->GetReport(r);
            count[i++] = kernel::R32(r + 8);
        });
        if (count[0] != count[1]) LOG_FIRST(50, "twin: frame %llu a visibility test counts %u pixels, %u before", (unsigned long long)frame_, count[0], count[1]);
    }

private:
    using Job = std::function<void(gpu::Backend*)>;
    template <typename F>
    static void Time(F&& f) {
        uint64_t t = glcount::Now();
        f();
        glcount::t_counts.all_ns += glcount::Now() - t;
    }
    void Post(const Job& job) {
        posted_job_ = job;
        job_ = &posted_job_;
        posted_.fetch_add(1);
        posted_.notify_one();
    }
    void Wait() {
        uint32_t want = posted_.load();
        for (uint32_t d = done_.load(); d != want; d = done_.load()) done_.wait(d);
    }
    void Both(const Job& job) {
        Post(job);
        Time([&] { job(new_.get()); });
        Wait();
    }
    // for calls that write guest memory
    void InTurn(const Job& job) {
        Time([&] { job(new_.get()); });
        Post(job);
        Wait();
    }

    void Skip() {
        bool skip = long(frame_) < from_;
        if (skip == skipping_) return;
        skipping_ = skip;
        Job set = [skip](gpu::Backend*) { skip ? glEnable(0x8C89) : glDisable(0x8C89); };  // GL_RASTERIZER_DISCARD
        Both(set);
    }

    struct Image {
        TwinTarget t;
        std::vector<uint32_t> px;
    };
    // on the renderer's own thread, its framebuffer binding left as it was
    static void Read(const std::map<uint64_t, TwinTarget>& targets, std::map<uint64_t, Image>& out) {
        GLint bound = 0;
        glGetIntegerv(0x8CA6, &bound);  // GL_DRAW_FRAMEBUFFER_BINDING
        GLuint fbo = 0;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        for (auto& [key, t] : targets) {
            Image& im = out[key];
            im.t = t;
            im.px.resize(size_t(t.w) * t.h);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.depth ? 0 : t.tex, 0);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, t.depth ? t.tex : 0, 0);
            glReadBuffer(t.depth ? GL_NONE : GL_COLOR_ATTACHMENT0);
            glDrawBuffer(t.depth ? GL_NONE : GL_COLOR_ATTACHMENT0);
            glReadPixels(0, 0, GLsizei(t.w), GLsizei(t.h), t.depth ? GL_DEPTH_STENCIL : GL_BGRA, t.depth ? GL_UNSIGNED_INT_24_8 : GL_UNSIGNED_BYTE,
                         im.px.data());
        }
        glBindFramebuffer(GL_FRAMEBUFFER, GLuint(bound));
        glDeleteFramebuffers(1, &fbo);
    }
    // a wrong pixel in every target of the renderer worked on
    void Spoil() {
        std::map<uint64_t, TwinTarget> targets;
        NewTargets(new_.get(), targets);
        GLint bound = 0;
        glGetIntegerv(0x8CA6, &bound);
        for (auto& [key, t] : targets) {
            if (t.depth) continue;
            GLuint fbo = 0;
            glGenFramebuffers(1, &fbo);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
            glEnable(GL_SCISSOR_TEST);
            glScissor(5, 7, 1, 1);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glClearColor(0.31f, 0.62f, 0.93f, 0.44f);
            glClear(GL_COLOR_BUFFER_BIT);
            glDeleteFramebuffers(1, &fbo);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, GLuint(bound));
    }
    static void WriteTga(const std::string& name, const Image& im) {
        FILE* f = std::fopen(name.c_str(), "wb");
        if (!f) return;
        uint8_t head[18] = {0, 0, 2};
        head[12] = uint8_t(im.t.w), head[13] = uint8_t(im.t.w >> 8), head[14] = uint8_t(im.t.h), head[15] = uint8_t(im.t.h >> 8);
        head[16] = 32, head[17] = 0x28;
        std::fwrite(head, 1, 18, f);
        std::fwrite(im.px.data(), 4, im.px.size(), f);
        std::fclose(f);
    }
    // true when a pixel differs
    bool Compare(const char* what) {
        std::map<uint64_t, Image> a, b;
        Job read = [&](gpu::Backend* side) {
            std::map<uint64_t, TwinTarget> targets;
            bool now = side == new_.get();
            now ? NewTargets(side, targets) : OldTargets(side, targets);
            Read(targets, now ? a : b);
        };
        // outside the times counted
        Post(read);
        read(new_.get());
        Wait();
        bool differs = a.size() != b.size();
        if (differs) LOG_FIRST(20, "twin: %s %llu: %zu targets, %zu before", what, (unsigned long long)frame_, a.size(), b.size());
        for (auto& [key, im] : a) {
            auto it = b.find(key);
            if (it == b.end() || it->second.px.size() != im.px.size() || it->second.t.w != im.t.w) {
                differs = true;
                LOG_FIRST(20, "twin: %s %llu: target %08X %ux%u %s has no equal before", what, (unsigned long long)frame_, im.t.data, im.t.gw,
                          im.t.gh, im.t.depth ? "depth" : "colour");
                continue;
            }
            targets_compared_++;
            const std::vector<uint32_t>& other = it->second.px;
            if (!std::memcmp(im.px.data(), other.data(), other.size() * 4)) continue;
            differs = true;
            size_t n = 0, first = 0;
            for (size_t i = 0; i < other.size(); i++)
                if (im.px[i] != other[i] && !n++) first = i;
            LOG_FIRST(200, "twin: frame %llu %s %llu: target %08X %ux%u %s: %zu pixels differ, first at %zu,%zu: %08X, %08X before",
                      (unsigned long long)frame_, what, (unsigned long long)frame_draws_, im.t.data, im.t.gw, im.t.gh, im.t.depth ? "depth" : "colour", n, first % im.t.w,
                      first / im.t.w, im.px[first], other[first]);
            if (saved_ < 6) {
                std::string name = "cap/twin_" + std::to_string(frame_) + "_" + std::to_string(key);
                WriteTga(name + "_new.tga", im);
                WriteTga(name + "_old.tga", it->second);
                saved_++;
            }
        }
        return differs;
    }

    std::unique_ptr<gpu::Backend> new_, old_;
    const long from_ = Env("TWINFROM", 0);
    bool skipping_ = false, found_draw_ = false;
    uint64_t frame_ = 0, draws_ = 0, frame_draws_ = 0, compared_ = 0, different_ = 0, targets_compared_ = 0;
    int saved_ = 0;
    // the other renderer's thread
    Job posted_job_;
    const Job* job_ = nullptr;
    std::atomic<uint32_t> posted_{0}, done_{0};
};

}  // namespace harness
