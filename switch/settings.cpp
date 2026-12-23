#include "switch/settings.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

#include "core/log.h"

namespace sw {

namespace {

Settings g_now, g_start;
constexpr const char* kFile = "settings.ini";

std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// "auto", "stock" or MHz ("1785", "307.2")
uint32_t Hz(const std::string& v) {
    if (v.empty() || v == "auto") return kClockAuto;
    if (v == "stock") return 0;
    double mhz = std::atof(v.c_str());
    return mhz > 0 && mhz < 5000 ? uint32_t(mhz * 1e6 + 0.5) : 0;
}
std::string Mhz(uint32_t hz) {
    if (hz == kClockAuto) return "auto";
    if (!hz) return "stock";
    char b[24];
    if (hz % 1000000)
        std::snprintf(b, sizeof b, "%.1f", hz / 1e6);
    else
        std::snprintf(b, sizeof b, "%u", hz / 1000000);
    return b;
}
const char* RumbleKey(Rumble v) {
    switch (v) {
        case Rumble::Off: return "off";
        case Rumble::Low: return "low";
        case Rumble::High: return "high";
        default: return "medium";
    }
}
bool On(const std::string& v, bool def) {
    if (v == "on" || v == "1" || v == "yes" || v == "true") return true;
    if (v == "off" || v == "0" || v == "no" || v == "false") return false;
    return def;
}

}  // namespace

Settings DefaultSettings() { return Settings{}; }

void ClocksFor(const Settings& s, bool docked, uint32_t& cpu, uint32_t& gpu, uint32_t& mem) {
    cpu = s.cpu_hz == kClockAuto ? 1581000000u : s.cpu_hz;
    gpu = s.gpu_hz == kClockAuto ? (docked ? 768000000u : 614400000u) : s.gpu_hz;
    mem = s.mem_hz == kClockAuto ? 0u : s.mem_hz;
}
Settings& CurrentSettings() { return g_now; }
const Settings& StartSettings() { return g_start; }

void LoadSettings() {
    std::ifstream f(kFile);
    Settings s;
    std::string line;
    while (f && std::getline(f, line)) {
        size_t hash = line.find_first_of("#;");
        if (hash != std::string::npos) line.resize(hash);
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = Trim(line.substr(0, eq)), v = Trim(line.substr(eq + 1));
        for (char& c : v) c = char(std::tolower(uint8_t(c)));
        if (k == "resolution") {
            int n = std::atoi(v.c_str());
            if (n == 480 || n == 720 || n == 1080) s.resolution = uint32_t(n);
        } else if (k == "screen") {
            s.screen = v == "4:3-blur" ? Screen::Blur : Screen::Black;
        } else if (k == "upscaling") {
            s.sharp = v == "sharp";
        } else if (k == "anisotropic") {
            int n = std::atoi(v.c_str());
            if (n == 2 || n == 4 || n == 8 || n == 16) s.anisotropy = uint32_t(n);
            else if (v == "off") s.anisotropy = 1;
        } else if (k == "buttons") {
            s.buttons = v == "switch" ? Buttons::Switch : Buttons::Xbox;
        } else if (k == "rumble") {
            s.rumble = v == "off" ? Rumble::Off : v == "low" ? Rumble::Low : v == "high" ? Rumble::High : Rumble::Medium;
        } else if (k == "cpu_clock") {
            s.cpu_hz = Hz(v);
        } else if (k == "gpu_clock") {
            s.gpu_hz = Hz(v);
        } else if (k == "memory_clock") {
            s.mem_hz = Hz(v);
        } else if (k == "counter") {
            s.counter = v == "full" ? Counter::Full : v == "fps" ? Counter::Fps : Counter::Off;
        } else if (k == "volume") {
            int n = std::atoi(v.c_str());
            if (n >= 0 && n <= 100) s.volume = uint32_t(n);
        } else if (k == "renderer") {
            s.renderer = v == "cpu" ? Renderer::Cpu : v == "deko3d" ? Renderer::Deko3d : Renderer::OpenGl;
        } else if (k == "deko3d_failed") {
            s.deko3d_failed = On(v, false);
        } else if (k == "render_thread") {
            s.render_thread = On(v, true);
        } else if (k == "skip_intros") {
            s.skip_intros = On(v, false);
        } else if (k == "open_missions") {
            s.open_missions = On(v, false);
        } else if (k == "startup_log") {
            s.startup_log = On(v, false);
        } else if (k == "profile") {
            s.profile = On(v, false);
        }
    }
    g_now = g_start = s;
}

void SaveSettings() {
    const Settings& s = g_now;
    std::ostringstream o;
    o << "# 007: From Russia With Love for Switch: the port's settings, changed in its debug menu (hold ZL + ZR, press -).\n"
         "# Delete this file to go back to the recommended settings.\n"
      << "resolution=" << s.resolution << "p" << (s.resolution < 1000 ? "      " : "     ")
      << "# 480p (the console's), 720p, 1080p\n"
      << "screen=" << (s.screen == Screen::Blur ? "4:3-blur" : "4:3") << "    # 4:3, 4:3-blur (the sides black, or the picture blurred)\n"
      << "upscaling=" << (s.sharp ? "sharp" : "smooth") << "  # smooth, sharp\n"
      << "anisotropic=" << (s.anisotropy > 1 ? std::to_string(s.anisotropy) + "x" : std::string("off"))
      << "   # texture filtering: off, 2x, 4x, 8x, 16x\n"
      << "rumble=" << RumbleKey(s.rumble) << "      # off, low, medium, high\n"
      << "buttons=" << (s.buttons == Buttons::Switch ? "switch" : "xbox  ") << "      # xbox (by position, as the Xbox's), switch (by letter)\n"
      << "cpu_clock=" << Mhz(s.cpu_hz) << "      # stock (the console's own, no overclock), auto, or MHz\n"
      << "gpu_clock=" << Mhz(s.gpu_hz) << "\n"
      << "memory_clock=" << Mhz(s.mem_hz) << "\n"
      << "counter=" << (s.counter == Counter::Full ? "full" : s.counter == Counter::Fps ? "fps" : "off")
      << "         # the frame-rate counter: off, fps, full\n"
      << "volume=" << s.volume << "          # percent\n"
      << "renderer=" << (s.renderer == Renderer::Cpu ? "cpu   " : s.renderer == Renderer::OpenGl ? "opengl" : "deko3d")
      << "     # opengl, deko3d (experimental), cpu\n"
      << "deko3d_failed=" << (s.deko3d_failed ? "yes" : "no ") << "  # deko3d stopped in its first minute: OpenGL until deko3d is chosen again\n"
      << "render_thread=" << (s.render_thread ? "on" : "off") << "\n"
      << "skip_intros=" << (s.skip_intros ? "on" : "off") << "     # no logos nor legal screen at the start\n"
      << "open_missions=" << (s.open_missions ? "on" : "off") << "   # every mission can be chosen, for tests\n"
      << "startup_log=" << (s.startup_log ? "on" : "off") << "     # the log on screen while the game starts\n"
      << "profile=" << (s.profile ? "on" : "off") << "         # samples of where the CPU's time goes, into logs/prof.bin, for tests\n";
    std::string text = o.str();
    std::string tmp = std::string(kFile) + ".new";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    bool ok = f && std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f) ok = std::fclose(f) == 0 && ok;
    if (ok) {
        std::remove(kFile);
        ok = std::rename(tmp.c_str(), kFile) == 0;
    }
    if (!ok) LOGW("settings: %s could not be written", kFile);
}

}  // namespace sw
