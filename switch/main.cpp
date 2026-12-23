// Nintendo Switch entry: checks the launch mode and finds the game, then boots the recompiled image.
// Layout on the SD card (the folder of this .nro):
//   frwl.nro
//   game/                                the player's own copy, one of:
//     a disc image                         .iso .xiso .cci .cso, whole or split (name.1.iso, name.2.iso, ...)
//     default.xbe and the disc's folders   the disc's files
//   save/progress/                       the game's saves (the Xbox's E:\UDATA\<title>), made on the first run
//   save/data/                           the game's own data on the Xbox's hard disk (E:\TDATA\<title>)
//   cache/                               the rest of the Xbox's hard disk and the shader list: safe to delete
//   logs/                                frwl_NNN.log
//   settings.ini                         the debug menu's settings (ZL + ZR + -)
// and a copy of save/ in sdmc:/config/frwl/save/, kept up to date (switch/saves)
#include <switch.h>

#include <unistd.h>

#include <chrono>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "app/app.h"
#include "core/log.h"
#include "game/options.h"
#include "gpu/backend.h"
#include "image_symbols.h"
#include "kernel/game_source.h"
#include "kernel/kernel.h"
#include "switch/clocks.h"
#include "switch/folders.h"
#include "switch/menu.h"
#include "switch/profiler.h"
#include "switch/rumble.h"
#include "switch/saves.h"
#include "switch/screen.h"
#include "switch/settings.h"
#include "switch/state.h"

namespace fs = std::filesystem;

extern const char kImageSha1[];
extern const char kImageCode[];  // the SHA-1 of its game code (xbe/code.h), which other editions may share
// from the VERSION file, through switch/build.sh
#ifndef FRWL_VERSION
#define FRWL_VERSION "dev"
#endif
constexpr const char* kVersion = FRWL_VERSION;

namespace {

// a message on the screen until + is pressed
[[noreturn]] void Fail(const char* title, const std::string& detail) {
    sw::Message(title, detail, "Press + to go back to the Homebrew Menu.");
    PadState pad;
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        sw::Pump();
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        svcSleepThread(16'000'000);
    }
    logx::Sync();
    sw::clocks::Exit();
    sw::Close();
    std::exit(1);
}

// the Switch's language as the Xbox's (XC_LANGUAGE: 1 English, 3 German, 4 French, 5 Spanish, 6 Italian), French for
// any other. The game reads it for its disc error screen only (0x235400): its texts and voices follow the language
// chosen on its own screen
uint32_t ConsoleLanguage(std::string& name) {
    uint32_t code = 4;
    name = "unknown";
    if (R_FAILED(setInitialize())) return code;
    u64 lc = 0;
    SetLanguage lang;
    if (R_SUCCEEDED(setGetSystemLanguage(&lc)) && R_SUCCEEDED(setMakeLanguage(lc, &lang))) {
        name.assign(reinterpret_cast<const char*>(&lc), strnlen(reinterpret_cast<const char*>(&lc), 8));
        switch (lang) {
            case SetLanguage_ENUS:
            case SetLanguage_ENGB: code = 1; break;
            case SetLanguage_DE: code = 3; break;
            case SetLanguage_IT: code = 6; break;
            case SetLanguage_ES:
            case SetLanguage_ES419: code = 5; break;
            default: break;
        }
    }
    setExit();
    return code;
}

// buttons held as the program starts (the pad needs a few updates to report them)
uint64_t HeldAtStart() {
    PadState pad;
    padInitializeDefault(&pad);
    uint64_t held = 0;
    for (int i = 0; i < 6; i++) {
        padUpdate(&pad);
        held |= padGetButtons(&pad);
        svcSleepThread(16'000'000);
    }
    return held;
}

std::string Folder(const char* argv0) {
    std::string p = argv0 ? argv0 : "";
    size_t slash = p.rfind('/');
    if (slash == std::string::npos) return "sdmc:/switch/frwl";
    return p.substr(0, slash);
}

}  // namespace

int main(int argc, char** argv) {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    std::string dir = Folder(argc > 0 ? argv[0] : nullptr);
    chdir(dir.c_str());
    // a message when the port goes to the HOME menu, to give the system its clocks back (sw::clocks)
    appletSetFocusHandlingMode(AppletFocusHandlingMode_SuspendHomeSleepNotify);
    sw::LoadSettings();
    const sw::Settings& settings = sw::StartSettings();
    // held at start, for this start only: L no sound, R the CPU renderer, ZL OpenGL in place of deko3d (if deko3d's
    // picture is wrong, a way to the debug menu's Renderer), ZR the GPU renderer on the game's own thread
    uint64_t held = HeldAtStart();
    sw::g_no_sound = held & HidNpadButton_L;
    sw::menu::ApplyPicture(settings);
    // the renderer chosen in the debug menu. deko3d, when a start on it stopped before the game had drawn for a minute
    // (sw::Deko3dCheck), gives way to OpenGL until it is chosen again
    sw::Renderer renderer = (held & HidNpadButton_R) ? sw::Renderer::Cpu : settings.renderer;
    std::string renderer_note;
    if (renderer == sw::Renderer::Deko3d && (held & HidNpadButton_ZL)) {
        renderer = sw::Renderer::OpenGl;
        renderer_note = "OpenGL for this start (ZL held)";
    }
    if (renderer == sw::Renderer::Deko3d) {
        bool stopped = sw::Deko3dCheckFound();
        if (stopped && !settings.deko3d_failed) {
            sw::CurrentSettings().deko3d_failed = true;
            sw::SaveSettings();
        }
        if (stopped || settings.deko3d_failed) {
            renderer_note = stopped ? "the last start on deko3d stopped before the game had drawn for a minute: OpenGL this time and until deko3d is chosen again"
                                    : "deko3d stopped in its first minute once: OpenGL until deko3d is chosen again in the debug menu";
            renderer = sw::Renderer::OpenGl;
        }
    }
    sw::Init(renderer);

    AppletType at = appletGetAppletType();
    if (at != AppletType_Application && at != AppletType_SystemApplication)
        Fail("Not enough memory in this mode",
             "This was started from the Album, which gives homebrew only a small part of the Switch's memory.\n"
             "The game needs more than 1 GB.\n\n"
             "Open the Homebrew Menu by holding R while you start any game, then start this again.");

    const std::string title = std::string("007: From Russia With Love for Switch ") + kVersion;
    const std::string footer = "Quit: hold + and - together.  Logs: " + dir + "/logs";
    const std::string start_title = "007: FROM RUSSIA WITH LOVE";
    const std::string start_footer = std::string(kVersion) + "     Debug menu: hold ZL + ZR, press -     Quit: hold + and -";
    sw::Loading(start_title, "Looking for the game...", start_footer);
    sw::Pump();

    std::string game = dir + "/game";
    setenv("GAME_DIR", game.c_str(), 1);
    logx::Init((app::ExeDir() / "logs").string(), app::kGame.log);
    sw::StartWatch();
    if (settings.profile) sw::StartProfiler();
    u64 total = 0, used = 0;
    svcGetInfo(&total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
    svcGetInfo(&used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
    u32 hos = hosversionGet();
    LOGI("switch: %s, folder %s, applet type %d, firmware %u.%u.%u, memory %llu MB of %llu MB used", kVersion,
         dir.c_str(), int(at), HOSVER_MAJOR(hos), HOSVER_MINOR(hos), HOSVER_MICRO(hos),
         (unsigned long long)(used >> 20), (unsigned long long)(total >> 20));
    u64 cores = 0;
    svcGetInfo(&cores, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0);
    LOGI("switch: started from %s", argc > 0 && argv[0] ? argv[0] : "(no path)");
    LOGI("switch: core mask %llX, sound %s, built for %s SHA-1 %s", (unsigned long long)cores,
         sw::g_no_sound ? "off (L held)" : "on", IMAGE_XBE, kImageSha1);
    if (!renderer_note.empty()) LOGW("switch: %s", renderer_note.c_str());
    // deko3d is checked from here on: a start that stops before the game has drawn for a minute (Deko3dCheckFound
    // above) uses OpenGL the next time. This step of the start goes onto the card at once
    if (sw::UsingDeko3d()) sw::Deko3dCheckStart();
    LOGI("switch: screen %s", sw::ScreenInfo().c_str());
    logx::Sync();
    std::string console_name;
    kernel::g_language = ConsoleLanguage(console_name);

    // the player's copy: in game/, or beside the .nro
    kernel::GameSearch search = kernel::FindGameCopies({game, dir}, IMAGE_XBE, kImageSha1, kImageCode);
    std::string skipped;
    for (size_t i = 0; i < search.skipped.size() && i < 6; i++) skipped += "\n- " + search.skipped[i];
    if (search.copies.empty())
        Fail("Game not found",
             "Put your own copy of the game in\n  " + game +
                 "\nas one of these:\n"
                 "- a disc image: .iso, .xiso, .cci or .cso, also split for a FAT32\n"
                 "  card (name.1.iso, name.2.iso, ...: put all the parts there)\n"
                 "- the disc's files: default.xbe and its folders" +
                 (skipped.empty() ? std::string() : "\n\nThese files are there but cannot be used:" + skipped));

    sw::Loading(start_title, "Loading...", start_footer);
    sw::Pump();
    gpu::g_render_thread = sw::UsingGl() && settings.render_thread && !(held & HidNpadButton_ZR);
    LOGI("switch: screen %s, %s", sw::ScreenInfo().c_str(),
         gpu::g_render_thread ? "render thread"
         : !sw::UsingGl()     ? "no render thread"
         : (held & HidNpadButton_ZR) ? "no render thread (ZR held)"
                                     : "no render thread (settings)");
    LOGI("switch: console language %s, XC_LANGUAGE %u", console_name.c_str(), kernel::g_language);
    LOGI("switch: settings: %up, screen %d, upscaling %s, anisotropic %ux, rumble %d, buttons %s, clocks CPU %u "
         "GPU %u memory %u MHz (0 stock, 4294 auto), counter %d, volume %u%%, %s renderer, render thread %s, start-up log %s",
         settings.resolution, int(settings.screen), settings.sharp ? "sharp" : "smooth", settings.anisotropy, int(settings.rumble),
         settings.buttons == sw::Buttons::Switch ? "Switch layout" : "Xbox layout",
         settings.cpu_hz / 1000000, settings.gpu_hz / 1000000, settings.mem_hz / 1000000, int(settings.counter),
         settings.volume,
         settings.renderer == sw::Renderer::Cpu ? "CPU" : settings.renderer == sw::Renderer::OpenGl ? "OpenGL" : "deko3d",
         settings.render_thread ? "on" : "off",
         settings.startup_log ? "on" : "off");
    game::g_skip_intros = settings.skip_intros;
    game::g_open_missions = settings.open_missions;
    LOGI("switch: intros %s, missions %s", settings.skip_intros ? "skipped" : "shown", settings.open_missions ? "all open" : "as played");

    // the first copy: the release this build was made from when there is one
    kernel::GameCopy& copy = search.copies.front();
    if (!copy.same_release) {
        char id[16];
        std::snprintf(id, sizeof(id), "%08X", copy.title_id);
        Fail("Another game or version",
             copy.name + " holds \"" + copy.title + "\" (title " + id +
                 "),\nnot the game this build was made from.\n\n"
                 "This build runs only the game whose default.xbe has the SHA-1\n  " +
                 kImageSha1 + "\nThis one's is\n  " + copy.sha1);
    }
    if (copy.other_edition)
        LOGI("switch: another edition of the game (%s), with the game code this build was made from", copy.regions.c_str());
    LOGI("switch: the game from %s (%s)", copy.name.c_str(), copy.kind.c_str());

    // the saves in save/, the rest of the Xbox's hard disk in cache/
    sw::Folders folders = sw::SetUpFolders(app::ExeDir());
    // an update that replaced this folder took save/ with it: the copy kept in sdmc:/config puts it back
    if (sw::RestoreSaves(folders)) {
        sw::Loading(start_title, "Your saves were put back from their copy. Loading...", start_footer);
        sw::Pump();
    }
    kernel::UseSaveFolders(copy.title_id, folders.saves.string(), folders.title_data.string());

    if (copy.disc) kernel::MountDisc(std::move(copy.disc));
    if (app::kGame.init) app::kGame.init();
    if (!kernel::Boot(std::move(copy.xbe), IMAGE_XBE, copy.folder.string(), folders.cache.string()))
        Fail("The game did not start", "See the newest file in " + dir + "/logs");
    sw::StartSaveBackup(folders);

    // the guest runs on its own threads. This one keeps the applet alive, runs the debug menu and puts things on
    // screen: until the game draws its first picture, "Loading...", or with the start-up log on, the newest log
    // lines, so a photo says how far it got. It takes no lock a game thread could hold for long, so quitting works
    // even when the game hangs.
    uint64_t last_text = 0;
    kernel::NameHostThread("main");  // the menu and the applet, off the game's core (it is above the game's priority)
    while (appletMainLoop() && !sw::QuitRequested()) {
        svcSleepThread(16'000'000);
        sw::menu::Update();
        uint64_t now = armTicksToNs(armGetSystemTick());
        if (settings.startup_log && !sw::ShowingGame() && now - last_text > 250'000'000ull) {
            std::string recent;
            if (logx::Recent(22, recent)) {
                std::string cut;  // one screen line each
                size_t start = 0;
                while (start < recent.size()) {
                    size_t end = recent.find('\n', start);
                    if (end == std::string::npos) end = recent.size();
                    cut += recent.substr(start, std::min<size_t>(end - start, 76)) + "\n";
                    start = end + 1;
                }
                sw::Message(title, cut, footer);
                last_text = now;
            }
        }
        sw::Pump();
    }
    LOGI("switch: quitting");
    sw::Deko3dCheckQuit();
    sw::rumble::Stop();
    // what the game was still writing onto the card, then the saves' copy brought up to date
    kernel::FlushOpenFiles();
    sw::BackUpSavesNow();
    sw::clocks::Exit();
    logx::Sync();  // the lines not on the card yet (the watch thread puts them there every 250 ms)
    sw::Close();
    std::_Exit(0);
}
