# Third-party software

This repository holds sources only. The `.nro` is built by each player from their own copy of the game, with the
components below in it. It also holds the game's code, so it must not be shared. The license texts for the `.nro` are in
[`switch/LICENSES.txt`](switch/LICENSES.txt), which `switch/build.sh` puts beside it.

## Code this port starts from

All four are under the MIT License. The port's own code is too ([`LICENSE`](LICENSE)).

| Project | What comes from it | License text |
|---|---|---|
| [SpiderMan2-2004-NX](https://github.com/SantiBros/SpiderMan2-2004-NX) by SantiBros, commit `3dad2e3`, then 0.5.1 (`1aedbae`) | The Switch layer (`switch/`), the OpenGL renderer (`gl/`), the OpenGL side of the test harness, the PC tools (`tools/xbe/`, `tools/switch/`, `tools/analysis/`, most of `tools/test/`), and its changes to the SDK in `sdk/`. What is Spider-Man 2's own is removed | [`LICENSE.SpiderMan2-2004-NX`](LICENSE.SpiderMan2-2004-NX) |
| [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp) by TGP482, commit `99078b1` | `sdk/`: the recompiler that makes the game's C++, the Xbox runtime the game runs on (kernel, Direct3D 8, DirectSound, XAPI), the test harness | [`sdk/LICENSE`](sdk/LICENSE) |
| [007FRWL-XBERecomp](https://github.com/TGP482/007FRWL-XBERecomp) by TGP482, the PC port of the same game | The DirectSound effects and mix bins and the Direct3D 8 calls added to `sdk/runtime/xdk/`, the fixed pipeline's positions in `gl/glsl.cpp`, `src/game/films.cpp`, `src/game/intros.cpp`, most of `src/game/wide.cpp` and the scope mask in `gl/gl_backend.cpp`, the first two functions of `src/game/hooks.cpp` | [`LICENSE.007FRWL-XBERecomp`](LICENSE.007FRWL-XBERecomp) |
| [007-Project-Russia](https://github.com/M1LT0N3R2431/007-Project-Russia) by M1LT0N3R2431, the Android port, commit `72e1212` | `config/game.toml`, the same file as the PC port's, without its hooks and with the addresses this port added | [`LICENSE.007-Project-Russia`](LICENSE.007-Project-Russia) |

Smaller parts:

- `switch/profiler.cpp` and `tools/prof_report.py` follow [nightfire-nx](https://github.com/thcolin/nightfire-nx)'s
  profiler, which comes from [flatout2-sw](https://github.com/antoxa2584x/flatout2-sw) by antoxa2584x. Both are MIT.
- `switch/clocks.cpp` comes from SantiBros's own
  [NFS Most Wanted port](https://github.com/SantiBros/NFSMostWanted2012-Android-Switch) (MIT). Its table of clock rates
  was read in [sys-clk](https://github.com/retronx-team/sys-clk) (Beer-ware License).

## Linked into the `.nro`

| Component | Used for | License | Source / license text |
|---|---|---|---|
| [libnx](https://github.com/switchbrew/libnx) 4.12.0 | Nintendo Switch homebrew library, and the font of the start screen | ISC | [libnx's LICENSE.md](https://github.com/switchbrew/libnx/blob/master/LICENSE.md) |
| [deko3d](https://github.com/devkitPro/deko3d) 0.5.0 by fincs | A second way to draw, in `gl/dk_gl.cpp`. It does not work with this game and nothing starts it | zlib | [deko3d's LICENSE](https://github.com/devkitPro/deko3d/blob/master/LICENSE) |
| [libuam](https://github.com/averne/libuam) by averne (fincs's UAM as a library, with parts of Mesa) | The shader compiler of that second way | zlib; the Mesa parts MIT | [libuam's LICENSE](https://github.com/averne/libuam/blob/master/LICENSE) |
| [Mesa](https://mesa3d.org) 20.1.0, devkitPro's Switch port (`switch-mesa`) | OpenGL 4.3 and EGL for the GPU renderer, through its nouveau driver: what draws the game | MIT (most of it; see its license page) | [Mesa's license](https://docs.mesa3d.org/license.html), [devkitPro's mesa fork](https://github.com/devkitPro/mesa) |
| libdrm_nouveau, devkitPro's Switch port (`switch-libdrm_nouveau`) | The nouveau driver's access to the Switch's GPU | MIT | [devkitPro's libdrm_nouveau](https://github.com/devkitPro/libdrm_nouveau) |
| [newlib](https://sourceware.org/newlib/) (devkitA64) | C library | BSD-style, several authors | [newlib's COPYING.NEWLIB](https://sourceware.org/git/?p=newlib-cygwin.git;a=blob;f=COPYING.NEWLIB) |
| GCC runtime (libstdc++, libgcc; devkitA64) | C++ runtime | GPL-3.0 with the GCC Runtime Library Exception | [the exception](https://www.gnu.org/licenses/gcc-exception-3.1.html) |

None of these is in the repository. libnx, deko3d, Mesa, libdrm_nouveau, newlib and the GCC runtime come with
[devkitPro](https://devkitpro.org)'s Docker image, and `tools/switch/build_libuam.sh` builds libuam from its own
repository, at commit `f8c9eef`.

## In the PC tools only

Used to make the `.nro`, not part of it. CMake downloads them at the first build.

| Component | Used for | License |
|---|---|---|
| [Zydis](https://github.com/zyantific/zydis) v4.1.1 | Decoding the game's x86 code in `xbe_recomp` and `xbe_symbols` | MIT |
| [toml++](https://github.com/marzer/tomlplusplus) v3.4.0 | Reading `config/game.toml` | MIT |

## Used as references, not included

| Project | For |
|---|---|
| [XbSymbolDatabase](https://github.com/Cxbx-Reloaded/XbSymbolDatabase), [Cxbx-Reloaded](https://github.com/Cxbx-Reloaded/Cxbx-Reloaded), [xemu](https://github.com/xemu-project/xemu) | Finding the XDK's functions in `default.xbe`; how the Xbox and its GPU behave |
| [LZ4 block format](https://github.com/lz4/lz4/blob/dev/doc/lz4_Block_format.md) by Yann Collet | The LZ4 decoder in `sdk/runtime/kernel/image.cpp`, written from this description |
| [Repackinator / XboxToolkit](https://github.com/Team-Resurgent/Repackinator) by Team Resurgent | The CCI format |
| [ciso](https://github.com/antangelo/ciso) by antangelo | The CSO format |

The SDK's Windows build also uses Dear ImGui and SDL ([`sdk/THIRD_PARTY.txt`](sdk/THIRD_PARTY.txt)). The Switch port and
the test harness do not.
