<div align="center">

# frwl-nx

**007: From Russia with Love (Xbox, 2005) running natively on the Nintendo Switch.**

The game's own code, translated from x86 to C++ ahead of time and compiled for the Switch.
No CPU is emulated; the Xbox's system, sound and graphics are rebuilt around that code.

![Switch](https://img.shields.io/badge/Nintendo%20Switch-homebrew-E60012?logo=nintendoswitch&logoColor=white)
![OpenGL](https://img.shields.io/badge/OpenGL-4.3-5586A4?logo=opengl&logoColor=white)
![Status](https://img.shields.io/badge/status-early%2C%20playable-yellow)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

<img src="docs/images/london.webp" alt="London, the explosion at the start of the mission, at the game's full 30 frames per second" width="640">

[Status](#status) · [Performance](#performance) · [Build it](#build-it) · [Install](#install-on-the-switch) · [Controls](#controls) · [Playing together](#playing-together) · [Settings](#settings) · [Credits](#credits)

</div>

> [!IMPORTANT]
> **No game data is included, and no ready-made `.nro` either.** An `.nro` holds code made from the game, so you
> build it from your own Xbox disc. Please don't ask for game files or built files in the issues.

| Title | Istanbul, the car | The jetpack |
|:---:|:---:|:---:|
| ![Title screen, in French](docs/images/title.webp) | ![Driving through Istanbul](docs/images/car.webp) | ![Bond flying with the jetpack](docs/images/jetpack.webp) |

All pictures are captures from the console, with the port's frame-rate counter on the left.

## Status

| | |
|---|---|
| Movies, title, menus, in the disc's seven languages | ✅ checked in French |
| London, the first mission | ✅ finished and saved on the console |
| The 17 other missions, bonus ones included | ✅ start and run, played one to a few minutes each on the console |
| The end of those 17 missions | 🟡 results, save and map seen on Linux, the end being called by a test command: none was played to its end |
| Saves: create, load after a restart | ✅ |
| Docked mode | ❔ not tried yet. 720p and 1080p pictures seen on Linux |
| Multiplayer, 2 to 4 players: every map, classic, sabotage, dogfight, tournament | 🟡 played on Linux up to the scores, not on the console yet |
| American disc | 🟡 seen on Linux up to London, not on the console yet |
| Vibration, for each player | ❔ the game asks for it, not felt on the console yet. It is off in the game's own options until you turn it on |

Known problems:

- **Shaders are compiled again at every start**, because the Switch's OpenGL driver does not give compiled programs
  back. The port keeps a list of them in `cache/shaders.cache` and prepares them during the language screen and the
  logos, which run slowly for up to 20 seconds.
- **On the first runs that list is empty.** Each effect seen for the first time stops the picture for about 0.1 s,
  more when several come at once, as in London's opening explosion.
- Edges are a little sharper than on the Xbox, whose edge smoothing (2x Quincunx antialiasing) is not reproduced.

No crash was seen on the console in those minutes, nor in London from start to end.

## Performance

The game holds itself to 30 frames per second, which the port's log reads as 30.4. Its movies play at 25.

Measured on a Switch in handheld mode, on 23 December 2026, at the Xbox's 480p.
[sys-clk](https://github.com/retronx-team/sys-clk), a tool that sets the console's clocks, was at CPU 1785 MHz and GPU
768 MHz, and the port's counter read those clocks back, with the memory at 1331 MHz.

| Scene | Average fps | Lowest 5 seconds | Draw calls per frame |
|---|---|---|---|
| London, opening explosion | 30.4 | 30.4 | 1,938 |
| London, walking and shooting | 30.4 | 30.4 | 1,729 |
| Factory, with the jetpack | 30.4 | 30.3 | 1,071 |
| Istanbul 1, driving (earlier version) | 30.4 | 30.0 | 618 |

Over the 18 missions, the average is between 30.2 and 30.4, and the lowest 5 seconds were at 27.8, in a cutscene. The
drops came from shaders seen for the first time. Twelve of the missions, Istanbul 1 included, were measured the same day
with an earlier, slower version of the renderer. **At the console's stock clocks the game has not been measured.**

In London the rendering thread needs 16 ms of the 33 available. It needed 37 ms in the first version;
[the technical notes](docs/technical-notes.md) tell where the time went.

## Build it

You need:

- your **European (PAL)** Xbox disc of 007: From Russia with Love, as a disc image (`.iso`). Its `default.xbe`, the
  game's program, has the SHA-1 `dfb8a4707a4864fcddd80d6e751bfa823da35ca2`; step 2 takes it out of the image and shows
  it. The American one (`293728918a3b33e59d28356edd5379619ff0bda6`) differs only by its header; it was only tried on Linux, from the start to London;
- Docker, on macOS or Linux, with 5 GB of free space besides the disc image, and 4 GB of memory for 8 jobs. It was built
  on an Apple Silicon Mac, in about 20 minutes, and on an x86-64 Linux computer.

```sh
git clone https://github.com/thcolin/frwl-nx.git && cd frwl-nx
mkdir -p game assets && cp /path/to/your/disc.iso game/disc.iso

# 1. The tools: the Switch's compiler and libraries, then the recompiler
docker build -t frwl-nx -f tools/docker/Dockerfile .
run() { docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD:$PWD" -w "$PWD" frwl-nx "$@"; }
run sh -c 'cmake -S tools/xbe -B build-tools -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build-tools'

# 2. Take the program out of the disc image and translate it to C++, into generated/
run build-tools/xbe_extract game/disc.iso assets/default.xbe
run sha1sum assets/default.xbe
run build-tools/xbe_recomp config/game.toml --xdk sdk/xdk

# 3. Compile it for the Switch, into switch_sd/
run bash switch/build.sh
```

`xbe_recomp` prints about twenty `unimplemented` lines: that is normal. `run` lasts as long as the terminal: define it
again in a new one. If the compiler is killed for lack of memory, write `run env JOBS=4 bash switch/build.sh` for step
3; the default is one job per core. For an icon, put a 256x256 `assets/icon.jpg` there before step 3.

## Install on the Switch

You need custom firmware ([Atmosphère](https://github.com/Atmosphere-NX/Atmosphere)).

1. Copy `switch_sd/switch/frwl/` to the SD card, then your disc image into its `game/` folder, as it is (2.7 GB, so a
   FAT32 card takes it):

   ```
   sdmc:/switch/frwl/
   ├── frwl.nro
   ├── LICENSES.txt
   ├── game/disc.iso      your disc, under any name
   ├── settings.ini       written when you change a setting
   ├── save/              your saves. The port keeps a copy in sdmc:/config/frwl/save/
   ├── cache/             the shader list: keep it
   └── logs/
   ```

2. Add the game to the HOME menu with a **forwarder**: a small program that starts a homebrew as if it were a game, with
   all the console's memory. [Sphaira](https://github.com/NaGaa95/sphaira) can install one for `frwl.nro` from its list of
   homebrew. The port was tested with a forwarder built on a computer, not with Sphaira's: tell me if it works.
3. Start the game from the HOME menu. **+** and **−** held together quit it.

Without a forwarder, hold R while starting any installed game: the Homebrew Menu (`hbmenu.nro`, on your SD card) opens
with all the memory, and `frwl` is in it. This has not been tried. Opened from the Album, the Homebrew Menu does not
have enough memory, and the port says so.

## Saving

**The game never saves by itself.** It offers to at the end of a mission, after the results, and when you leave the
mission map: press **B** there and answer yes. In the middle of a mission, press **+**, quit the mission from Options,
then press **B** on the map. That loses the progress in the mission.

## Controls

Buttons go by name: A on the Switch is A on the Xbox, as the game's own prompts say.

| Xbox | Switch |
|---|---|
| A, B, X, Y | A, B, X, Y |
| Left and right trigger | ZL, ZR |
| White, Black | L, R |
| Start, Back | +, − |

**A** or **+** skips a movie, which the Xbox did not allow.

## Playing together

Two to four players share the screen. Each needs a Pro Controller or a pair of Joy-Con; the console's own Joy-Con count
as one. Turn the controllers on first, then choose Multiplayer: each player presses **+** to join, and takes a profile
of their own. A controller that goes off during a game keeps its place: the game pauses and asks for it.

This was written and tested on a computer, and has not been played on a console yet.

## Settings

Hold **ZL** and **ZR**, then press **−**: the port's own menu opens over the game. Each line has its explanation at the
bottom. They are kept in `settings.ini`. The ones a player may want:

| Setting | What it does |
|---|---|
| Resolution | 480p as on the Xbox, 720p or 1080p. Only 480p was measured with the current renderer |
| Screen | 4:3 as on the Xbox, with black or blurred sides, or 16:9: more of the scene at the sides, split screen included. Menus and movies stay 4:3. 16:9 was only seen on Linux so far |
| Upscaling | how the picture is enlarged to the screen: smooth, or sharp |
| Buttons | by letter, or placed as on an Xbox controller |
| CPU, GPU and memory clocks | stock unless you choose others. Leave them on stock if you use sys-clk |
| Frame-rate counter | off, frames per second, or everything |
| Skip intros | no logos at the start. The shaders are then prepared up to the menu and in loading screens |
| Open every mission | all of them on the map, for tests. Your save keeps its own list |

The language screen starts on the console's language: English, French, German, Spanish or Italian. Any other one starts
on French, and the disc's Dutch and Swedish are one press away.

If something breaks, open an [issue](../../issues) with the newest `frwl_NNN.log` of the `logs/` folder, and the
`crash.txt` beside it if there is one.

## How it works

1. `xbe_recomp` reads `default.xbe` with the addresses in `config/game.toml`, and writes its 55,854 functions as C++
   (`generated/`, never committed).
2. The runtime in `sdk/` stands in for the Xbox: kernel, disc, sound, controllers and
   Direct3D 8, its graphics library.
3. `gl/` draws what Direct3D is asked for with OpenGL, through switch-mesa, shaders included.
4. `switch/` is what is specific to Horizon, the Switch's system: start-up, screen, sound,
   controllers, clocks, saves, log.
5. `src/game/` replaces some of the game's functions: movies, languages, missions, and two bugs that only
   show when several cores run the game's threads at once.

| Path | What |
|---|---|
| `sdk/harness/` | the same code on Linux, without a Switch, drawn with OpenGL or by a slow CPU renderer |
| `tools/test/twin.sh` | two versions of the renderer side by side, compared pixel by pixel |
| `tools/prof_report.py` | shows where the console spends its time, from a run with `profile=on` in `settings.ini` |
| `tools/shader_list.py` | joins shader lists |

[The technical notes](docs/technical-notes.md) hold the game's addresses, the bugs found on the way and the
measurements. `gl/` also has a renderer for deko3d, the Switch's own graphics library, from the port below. It does not
work with this game and is switched off.

## Credits

- [SpiderMan2-2004-NX](https://github.com/SantiBros/SpiderMan2-2004-NX) by SantiBros: the Switch layer, the OpenGL
  renderer and the Linux harness come from this port of Spider-Man 2.
- [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp) by TGP482: the recompiler and the runtime, copied in `sdk/`
  with SantiBros's changes and this port's.
- [007FRWL-XBERecomp](https://github.com/TGP482/007FRWL-XBERecomp) by TGP482, the PC port of this game: sound effects,
  Direct3D calls, movie skipping, 16:9.
- [007-Project-Russia](https://github.com/M1LT0N3R2431/007-Project-Russia) by M1LT0N3R2431, the Android port of this
  game: the configuration this one starts from.
- [XbSymbolDatabase](https://github.com/Cxbx-Reloaded/XbSymbolDatabase), to find the Xbox libraries in the program.
- [devkitPro](https://devkitpro.org) for the compiler, libnx and switch-mesa, its OpenGL; [libuam](https://github.com/averne/libuam)
  by averne, a shader compiler.

## Legal

This is an unofficial fan project, not affiliated with Electronic Arts, Danjaq, MGM or Nintendo. 007: From Russia with
Love and its characters belong to their owners. The repository holds no game file and no code generated from the game.

The code is under the [MIT License](LICENSE). The parts taken from other projects keep their own notices, in the
`LICENSE.*` files and in [`sdk/LICENSE`](sdk/LICENSE). [THIRD_PARTY.md](THIRD_PARTY.md) lists everything that goes
into the `.nro`.
