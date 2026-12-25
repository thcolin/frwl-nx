#pragma once
#include <cstdint>
#include <string>

// The port's own settings, changed in the debug menu (ZL + ZR + -) and kept in settings.ini beside the .nro.
namespace sw {

enum class Counter { Off, Fps, Full };
// the 4:3 picture with black sides, or with the picture blurred there; or a 16:9 one (src/game/wide.cpp)
enum class Screen { Black, Blur, Wide };
enum class Rumble { Off, Low, Medium, High };
// the face buttons: by letter, as the game's prompts show them (the game's A is the Switch's A), or by position, as on
// the Xbox's controller (the game's A is the Switch's B, the bottom one)
enum class Buttons { Xbox, Switch };
// what draws the game: OpenGL through Mesa, or the CPU. deko3d (the Switch's own graphics API, through gl/dk_gl.cpp)
// does not work with this game: nothing chooses it
enum class Renderer { Cpu, OpenGl, Deko3d };
// a clock setting: 0 the system's own clock, kClockAuto the port's choice for the game (ClocksFor), else Hz
constexpr uint32_t kClockAuto = 0xFFFFFFFFu;

struct Settings {
    uint32_t resolution = 480; // the picture drawn this many pixels tall: 480 as the console, 720, 1080
    Screen screen = Screen::Black;
    bool sharp = false;        // the picture and the movies enlarged with a sharper filter
    uint32_t anisotropy = 1;   // textures' anisotropic filtering: 1 none, 2, 4, 8, 16
    Rumble rumble = Rumble::Medium;
    Buttons buttons = Buttons::Switch;
    uint32_t cpu_hz = 0;       // 0 the system's own clock (no overclock until the player chooses one), kClockAuto
    uint32_t gpu_hz = 0;       // the port's choice for the game, else Hz
    uint32_t mem_hz = 0;
    Counter counter = Counter::Off;
    uint32_t volume = 100;     // percent of the game's sound
    Renderer renderer = Renderer::OpenGl;  // the next start
    bool deko3d_ignored = false;  // settings.ini asked for deko3d
    bool deko3d_failed = false;   // deko3d did not get through its first minute (screen.cpp)
    bool render_thread = true; // the GPU renderer on a thread of its own (the next start)
    bool skip_intros = false;  // the logos and the legal screen not shown at the start (the next start)
    bool open_missions = false;  // every mission can be chosen, for tests (the next start)
    bool startup_log = false;  // the newest log lines on screen while the game starts (the next start)
    bool profile = false;      // the sampling profiler, for tests: only settings.ini turns it on (the next start)
};

// the recommended ones
Settings DefaultSettings();
// the clocks the settings ask for now, in Hz (0 the system's): Auto, the recommended overclock, is a medium one:
// 1581 MHz CPU, 614.4 MHz GPU in handheld mode (768 MHz, the console's own, docked) and the console's own memory
// clock. The system's own clocks are the default: the port overclocks only when the player chooses it
void ClocksFor(const Settings& s, bool docked, uint32_t& cpu_hz, uint32_t& gpu_hz, uint32_t& mem_hz);
// what the menu shows and changes, and what this run started with
Settings& CurrentSettings();
const Settings& StartSettings();
// settings.ini in the current folder; missing or unreadable values keep their defaults
void LoadSettings();
void SaveSettings();

}  // namespace sw
