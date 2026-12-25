# Technical notes

What was learned about the game and the port, for whoever works on either. Addresses are guest addresses in the European
`default.xbe` (SHA-1 `dfb8a4707a4864fcddd80d6e751bfa823da35ca2`). `sub_XXXXXXXX` is the function recompiled from that
address. The American disc has the same game code, at the same addresses.

- **Guest, host**: the Xbox game's code and memory; the port's own code, which runs it.
- **Fixed pipeline, vertex program**: the Xbox's two ways to place a vertex, by settings or by a small program.
- **OpenGL program**: a vertex and a fragment shader linked together. **Target**: a surface the game draws into.
- **Render thread**: the host thread that turns the game's Direct3D calls into OpenGL ones.
- **CPU renderer**: `sdk/harness/reference_renderer.cpp`, which draws without a GPU, slowly.
- **SDK**: Xbox XBE Recomp at commit `99078b1`, in `sdk/`. **PC port**: 007FRWL-XBERecomp, the same game on Windows. These
  and the other projects named here are in [THIRD_PARTY.md](../THIRD_PARTY.md).

## The recompiled game

`xbe_recomp` finds 55,854 functions and writes them as 128 C++ files. `config/game.toml` names the library functions the
host replaces. It starts from 007-Project-Russia's, without its hooks; the eight addresses added here say in a comment how
each was found. A `sub_XXXXXXXX` written in `src/game/` takes the place of the recompiled function, which stays callable
as `__imp__sub_XXXXXXXX`.

## The game's clock

`sub_00335960` measures the milliseconds since the frame before, keeps them between 1 and 50 (`0x7379DC`, `0x7379E0`), and
moves the game by that much (`0x824364`, in seconds; `0x824360` is the total in ms). The game therefore keeps its speed when
frames drop, down to 20 a second, and slows only below.

## Split screen

The missions' object (`[0x77F570]`) is shared by the two modes: `+0xA8` is 1 in multiplayer, `+0xB4` the list of maps,
`+0xB8` the chosen one, and bit 0 of `+0xBC` is set while one is played. The rules are in `[0x77F708]`: `+0xC` the game type
(0 classic, 1 sabotage, 2 dogfight), `+0x54` the number of players, `+0x58` the time limit in minutes, `+0x5C` the score
limit, bit 7 of `+0x60` teams, and `+0x550` the character of each port's player, -1 without one.

- **Controllers.** `switch/pads.cpp` gives each player their controllers, by the rule at the top of `switch/pads.h`. From the
  choice of the characters to the way back to the multiplayer menu (`MatchPorts`, `src/game/match.cpp`), a controller that
  goes off leaves its place empty: the game pauses and asks for that port's controller.
- **Buttons held together** that belong to the port, ZL + ZR + − and + with −, count on one controller only.
- **Cost of four views.** 640 to 1,400 draws a frame on average, depending on the map and the game type, against 1,938 in
  London. The highest 5 seconds were at 2,440 draws, in the Istanbul headquarters, and Piazza San Carlo has the most vertices, up to
  400,000. On the same Linux computer, the heaviest matches take up to 1.35 times London's render thread and 1.2 times its
  game thread, averaged over a match. From London's 16 ms on the console, that makes about 22 ms of rendering for the 33
  available. This is an estimate: no match was measured on the console.
- **Vibration** is off for every player until they turn it on in the pause menu. The game then asks for it port by port.
- **Dogfight** only starts on Piazza San Carlo and in the gypsy camp, the silo and the clandestine depot. On the three
  other maps the game asks for another map or type.
- **Test of the rule**, on a computer: `cc -o nx_slots tools/test/nx_slots_test.c && ./nx_slots`.

## 16:9

The Xbox game has no widescreen mode: its scripts' `GetWidescreen` always answers no (`0x1BF830`) and `SetWidescreen` does
nothing. `src/game/wide.cpp`, after the PC port, adds one. The game still lays its picture out on 640x480; the renderer
draws that 4/3 wider (853x480), and:

- **the view**: `RwCameraSetViewWindow` (`0x264900`) gives the cameras that draw to the screen a wider window, for one view
  or split screen's (640x240, 320x240). The game culls with the same window, so what comes in at the sides is drawn;
- **the HUD**: each widget (tree walk `0x3583B0`) is squeezed back and anchored left, centre or right by its place in its
  view. The markers over players and bombs follow a point of the scene, and are squeezed about their own middle;
- **menus and movies** (`0x2DDE7B`, `0x438370`) stay 4:3 in the middle, black beside them. The panel that tells a player
  who killed them comes from the menus' player too, and stays in the middle of that player's view;
- **the sniper rifle's mask** is a quad the size of the view, and the only flat draw with its texture coordinates in `v9`.
  `IsScopeMask` in `gl/gl_backend.cpp` finds it, and its circle keeps its shape.

On the same Linux computer, 16:9 costs London nothing, and a four-player sabotage match in the Istanbul headquarters, the
heaviest, 16% more of the render thread and 13% more of the game's, one match of each compared. The GPU also fills a third
more pixels. None of this was measured on the console.

`WIDE=1` turns it on in the Linux harness, `WIDE` and `NARROW` in a script switch while it runs.

## Bugs that come from running on several cores

The Xbox has one core. Two pieces of EA's code rely on it.

### Stream reader stuck when a movie opens

`sub_004CEE64` hands the next chunk of a `STRM` stream to its reader. It reads the count of ready bytes (`reader+0x8`, at
`0x4CEE85`), then the pointer to the next chunk (`reader+0xC`, at `0x4CEE8F`), and only then takes the stream's lock. The
file thread (`sub_004CE70A`) writes both under that lock, the count at `0x4CE7D0` and the pointer at `0x4CE7D8`. On
another core, a reader that falls between the two writes follows a pointer nobody has set, and loops.

Fix, `src/game/hooks.cpp`: once the count is not zero, the reader takes the lock and lets it go before the original code
runs. With a 20 ms pause added between the two writes, the game froze on its first movie without the fix, and reached the
end of the test with it. NightFire, by the same publisher, has the same race.

### Music library that stops answering

The 30 public functions of PATH, EA's music library (`0x4C386A` to `0x4CAE63`), all start with `0x4C3839`. It adds 1 to a
counter at `0x844EDC` and refuses the call unless the result is 1; the function takes 1 off at its end. Neither is atomic.
Two things follow when the sound thread and the game's thread call at once:

- a change is lost, the counter never comes back to 0, and the library refuses every call from then on;
- one thread clears the current project (`0x844EF0`) while the other reads through it at `0x4C3C2D`, at guest address
  `0x44`. This is issue #24 of the PC port.

Fix, `src/game/music.cpp`: the 30 functions take the game's own sound lock first (`0x30DD17`, `0x30DD25`). With a second
lock of the port's own, two threads could each hold one and wait for the other's. With 4,000 volume changes a frame, the
counter was stuck 3 runs out of 3 without the fix, and never with it, over 10.8 million calls.

## Bugs in the picture

### Fused multiply-add

For ARM, GCC turns `a * b + c` into one instruction with a single rounding. The Xbox's processor has no such instruction,
so the game's results differed from the original in their last bits. `switch/build.sh` and `sdk/harness/build.sh` compile
with `-ffp-contract=off`. An object of the recompiled code is only rebuilt when its source is newer: after a change of
flags, delete `build-switch/gen/`.

### Shadows with holes

A shadow draws the ground again with a vertex program, a less-or-equal depth test and no depth write. The ground itself
went through the fixed pipeline. The two paths rounded differently, so the same surface got two neighbouring depths and
the shadow lost the test here and there.

Fix: the fixed pipeline now computes a position with the steps of a vertex program (`FixedVertex` in `gl/glsl.cpp`), from
a matrix product summed in the order of the game's own at `0x3FE670` (`MatMul` in `gl/gl_backend.cpp`), and with the same
screen scale (`ViewportConstants` in `sdk/runtime/gpu/state.h`). It needs `-ffp-contract=off` to hold.

### Multisampling counted twice, then not enough

The game creates its frame buffers in 2x MSAA (`multisample 1121` in the log). On the Xbox they are 1280 pixels wide for
640 shown. The host makes them 640 wide, so the 2x mode must not halve the picture again: `UpdateAntiAlias`
(`sdk/runtime/xdk/d3d8.cpp`) counts samples relative to what `CreateDevice` asked for.

Flames, smoke, sparks and glows are drawn in 4x mode, which `0x3B2510` turns on and `0x3B2530` off. In that mode the
Xbox's Direct3D library divides the screen scale it keeps at `CDevice+0x95C` and `+0x960`
(`D3D_CommonSetMultiSampleModeAndScale`, `0x5E40A0`), and the hardware multiplies it back. The host multiplied without
dividing, and these effects came out too low, at twice their distance from the top. `UpdateAntiAlias` now writes that
scale and `ViewportConstants` uses it.

The port does not reproduce the Xbox's 2x Quincunx filter, which smooths edges: its picture is a little sharper.

### Grid drawn from vertex numbers

At `0x3CFB5E` the game writes vertex numbers straight into the GPU's command buffer (method `0x1800`). The SDK ignored
them; `sdk/runtime/xdk/d3d8.cpp` now draws them. Two missions, Ruins and Border, use it, for an effect not identified.

## Changes to the game

- **Language screen** (`src/game/hooks.cpp`). `language.swf` puts its cursor on the line `GetLanguage` returns
  (`sub_0001AEF2`), always English until `SetLanguage` (`sub_00016B40`) is called. Until then, the port returns the line
  of the console's language, looked up by its code in the game's own table. `ConsoleLanguage` in `switch/main.cpp` knows
  English, German, French, Spanish and Italian. Any other console language gives French.
- **Movies** (`src/game/films.cpp`). A or Start ends a movie that does not loop, by the path of its natural end (byte
  `+0x22` of the player, read by `sub_00362C80`). The press must be a new one, and the game sees no button until all are
  let go, so the next screen does not react to it.
- **Logos** (`src/game/intros.cpp`). With `skip_intros=on`, the movie and screen nodes of the boot flow (`sub_00018369`,
  `sub_00014147`) end at once.
- **Missions** (`src/game/missions.cpp`). `sub_000160E1` gives a mission's state: 0 locked, 1 open, 2 finished. With
  `open_missions=on`, 0 reads as 1. Nothing goes into the save.

## The render thread

This thread sets the pace. In London, about 1,900 draws a frame, it needed 37 ms a frame in the first version, which ran
at 24 to 27 frames per second. It now needs 16 ms, and the game runs at its limit, 30.4 in the port's log.

### Where the time went

Samples of the render thread, London, standing still, before any change and with the profiler on: 40.4 ms a frame.

| Part | ms | Why |
|---|---|---|
| Draws inside Mesa, waiting excluded | 8.3 | Mesa checks everything that changed, over about forty functions |
| Waiting for the GPU | 7.7 | Textures deleted while still in use, see below |
| `GlBackend::Draw` and `memcmp` | 3.8 | Constants built, compared and sent whole at each draw |
| Copy of vertices and indices | 2.5 | 5.4 MB a frame, into uncached memory |
| `Sampler`, `Hash`, `Program`, `Describe` | 2.3 | Keys computed again with nothing changed |
| `gpu::Assemble` | 2.2 | Index bounds and stream layout done again at each draw |
| `steady_clock::now` | 0.9 | About twenty clock reads a draw |
| The rest | 12.7 | Requests to the system (2.6) and many small functions |

**No texture may be created or deleted during play.** `nouveau_bo_del` in libdrm_nouveau 1.0.1 waits until the GPU is done
with the memory it frees. Mesa frees it at the next submission, so the wait shows up elsewhere, in `glFenceSync` or
`eglSwapBuffers`. Creating a texture is as slow.

### Three changes

| Change | Per frame in London, before and after |
|---|---|
| Target textures wait in a pool (`spares_`) for the next target of their size. The game uses the one at `0x83B00000` as 128x128 then 640x480 in every frame | 2 textures made again, then 0 |
| A draw only redoes what changed since the one before. Vertices sit at a multiple of their stride. Only the constants the shaders read are sent | 14,800 OpenGL calls, then 9,500 |
| One OpenGL vertex array per vertex format. The vertex layout is reused from draw to draw. The game's thread compares 1 KB of the simple render states instead of 8 | 9,500 calls, then 5,250 |

On the console, the first took the render thread from 37.2 to 28.7 ms, and all three to 16.3.

### State::changed

The render thread only receives the differences between two draws. It notes which parts of the state they touch
(`kChanged...` in `sdk/runtime/gpu/state.h`), and `StaleFrom` in `gl/gl_backend.cpp` turns that into what must be redone.
In London, 42% of the draws change nothing, 25% only constants or vertices, 28% a texture. To keep it right:

- a field added to `State` counts as `kChangedOther`, which redoes everything, until it is given a part of its own;
- a simple render state read by a renderer must be in `StateRanges` (`sdk/runtime/gpu/render_thread.cpp`), or the render
  thread never receives it.

### Proof with two renderers

`tools/test/twin.sh` builds a harness with two renderers, this tree's and an earlier commit's. Both get the same draws,
each on a thread and an OpenGL context of its own, and every target is compared before each frame is shown, colour and
depth (`sdk/harness/gl_twin.h`). The changes above were compared over 100 to 1,000 frames in London, Gypsy Camp, Factory
and Train: no pixel differed.

### Left aside

- **Joining draws** of the same state. A first try joined 117 of London's 1,870 draws, because it refused vertex ranges
  more than 2 KB apart. Expected gain if all were joined: 2 to 3 ms, not measured. Risk: the order of transparent draws.
- **Vertices kept on the GPU.** Of 5.4 MB a frame, 3.2 MB did not change since the previous frame, and 1.9 MB was already
  sent in the same one. It would take a reliable way to know when the game writes to that memory again.
- **Moving the lights to the end of the fixed pipeline's constants.** They take 896 of 2,128 bytes and are often off. The
  text of the shaders would change, so every shader list would start over.
- **deko3d.** `gl/dk_gl.cpp` comes from the Spider-Man 2 port and does not work with this game. `renderer=deko3d` is
  ignored, with a line in the log.

## Profiler

`profile=on`, written by hand in `settings.ini`. `switch/profiler.cpp` stops the render thread and the game's busy threads
1,000 times a second and notes the address, the caller and up to 13 return addresses. The samples go to `logs/prof.bin`,
about 8 MB a minute; each start begins a new file.

```sh
python3 tools/prof_report.py prof.bin build-switch/frwl.elf frwl_NNN.log --time 60-120
python3 tools/prof_report.py prof.bin build-switch/frwl.elf frwl_NNN.log --under _mesa_Draw
```

Copy `prof.bin` and the log from the card's `switch/frwl/logs/`; the script runs on the computer that made the build.
`frwl.elf` must be the one of the `.nro` that ran. Every 5 seconds the log also has `perf:` lines: frames per second,
draws, the render thread's time by part, what was sent to OpenGL. In play, `targets` must stay at 0 on them.

## Shader lists

The Switch's Mesa cannot save a compiled program, so each start compiles them again. `cache/shaders.cache` keeps their
GLSL text (`ShaderList` in `gl/gl_backend.cpp`) and `Warm` builds one program a frame, only in frames of fewer than 64
draws: language screen, logos, movies, loading. A program missing from the list is compiled at its first draw.

- One program takes about 70 ms on the console. A list of 250 is done about 18 s after the start.
- The text depends on two settings: "Upscaling: Sharp" in the port's menu and a resolution above 480p add programs of their own.
- The harness makes the same text as the console, so a list made on one serves on the other.
- A change to the text of a shader needs a new `kShaderGenerator`, or the old programs are built for nothing.
- `tools/shader_list.py` joins lists and compares two. Their text is made from the game's shaders: keep it out of git.

## Measurements on the console

Handheld, 480p, CPU 1785 MHz, GPU 768 MHz. Each `perf:` line of the log is an average over 5 seconds; the first seconds of
a mission are left out, so London's opening explosion, at 1,938 draws, is not in this table. With the render thread as it is now:

| Mission | Frames per second, average and lowest | Draws a frame, average and highest | Render thread in ms, average and highest |
|---|---|---|---|
| London | 30.4, 30.4 | 1,882, 1,915 | 16.3, 16.4 |
| Factory | 30.4, 30.3 | 1,071, 1,889 | 13.3, 16.6 |
| Sniper Alley | 30.4, 30.2 | 773, 1,151 | 9.6, 14.5 |
| Airport | 30.4, 30.4 | 684, 745 | 8.1, 8.7 |
| Border | 30.4, 29.9 | 543, 1,209 | 5.3, 6.8 |
| Istanbul 3 | 30.4, 28.9 | 521, 1,190 | 6.3, 11.2 |

The 12 other missions were only measured before draws were limited to what changed. Their averages go from 30.2 to 30.4
frames per second, with 412 to 800 draws. The lowest 5 seconds were at 27.8, in Gypsy Camp. The mission map runs at 25,
the pace of the movie behind it.

## The Linux harness

The recompiled game, the runtime and the renderers on Linux, without a window or a controller (`sdk/harness/`). It was run
in Docker on ARM64 and on x86-64, where `ARCH` is left out. After the README's steps 1 and 2:

```sh
docker build -t frwl-nx-harness --target harness -f tools/docker/Dockerfile .
harness() { docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD:$PWD" -w "$PWD" frwl-nx-harness "$@"; }

# the same memory layout as the Switch build, and the OpenGL renderer
harness env DEFS="-DXBE_SEGMENTED=1 -DXBE_GL_HARNESS" LIBS=-lEGL ARCH="-march=armv8-a+crc+crypto" \
    bash sdk/harness/build.sh -r . -g generated/game -o out/harness -n frwl \
    -e gl/gl_api.cpp -e gl/glsl.cpp -e gl/gl_backend.cpp

# 60 seconds of the game: the log goes to out/run/logs/, a picture every 150 frames to out/run/cap/
mkdir -p out/run
harness env -C out/run GL=1 RT=1 GLCAP=150 timeout -s KILL 60 ../harness/frwl ../../game/disc.iso
```

With `--device /dev/dri` and the group of `/dev/dri/renderD128` (`--group-add`) in the `docker run`, OpenGL uses the
computer's GPU. On an Intel UHD 630, the game then holds its 30 frames per second, four-player matches included.

| Variable | What it does |
|---|---|
| `GL=1` | Draws with OpenGL, on the GPU when the container has one, else on llvmpipe, Mesa's software driver. Without it, frames are only counted, unless `SWITCH` or `REF` asks for the CPU renderer |
| `RT=1` | The renderer on a render thread, as on the Switch |
| `GLCAP=N`, `GLCAP_AT="f f"` | Saves every Nth frame, or these ones, as `cap/gl_<frame>.tga` |
| `SCRIPT=file` | Presses buttons: lines of `frame buttons [frames held]`. `200 A 10` accepts the language |
| `PADS=n` | Controllers on ports 1 to n. In a script, `P2-A` presses player 2's A and `P2-UNPLUG 90` turns their controller off for 90 frames |
| `FRAMEMS=66` | No frame shorter than 66 ms, to see the game on a slower machine |
| `XBE_LANGUAGE=n` | The console's language: 1 English, 3 German, 4 French, 5 Spanish, 6 Italian |
| `SKIP_INTROS=1`, `OPEN_MISSIONS=1`, `SAVES=1` | As in `settings.ini`; saves in `save/`, as on the Switch |
| `FILESWAP="a=b"` | Opens file `b` when the game asks for `a`: a short movie in place of a long one |
| `PULSE=1` | Every 2 seconds, the function each game thread is in. For hangs |
| `GLCOUNT=1` | Counts the OpenGL calls of a frame, by function |
| `SWITCH=1`, `REF=N` | Without `GL`: the CPU renderer at the Switch's pace, or on every Nth frame |
| `REFAT="f f"` | With `GL`: these frames drawn by the CPU renderer too, to compare |
| `TWINFROM=f`, `TWINDRAW=f`, `TWINSEED=f` | For a twin build: draws nothing before frame f; names the first different draw of frame f; puts one wrong pixel in frame f, to see it found |

The others are described at the top of the files in `sdk/harness/`. To compare the renderer with an earlier commit's, run
`harness bash tools/test/twin.sh <commit>`, then `out/twin/frwl` as above, without `RT` while a movie plays.

The harness's pictures have three faults of their own:

- After a `REFAT` frame, OpenGL's pictures are wrong: the CPU renderer wrote into the game's memory.
- The CPU renderer ignores the fixed pipeline's lights and the smaller levels of textures: some objects come out white.
- llvmpipe cuts the red curtain of a failed mission at an angle. On the console it is straight.
