# Third-party software

The port is built with the following software, with thanks to its authors. The repository is private and holds no
binary: the `.nro` is built from the owner's copy of the game, with these components in it. Their license texts go
beside it in [`livraison/LICENSES.txt`](livraison/LICENSES.txt).

## In the `.nro`

| Component | Used for | License | Source / license text |
|---|---|---|---|
| [SpiderMan2-2004-NX](https://github.com/SantiBros/SpiderMan2-2004-NX) by SantiBros | The Switch layer (`switch/`, `gl/`), the test harness and its changes to the SDK in `sdk/`, without what is Spider-Man 2's | MIT | [`LICENSE`](LICENSE) |
| [007-Project-Russia](https://github.com/M1LT0N3R2431/007-Project-Russia) by M1LT0N3R2431 | `config/game.toml`; its `src/` comes from the PC port below | MIT | [its LICENSE](https://github.com/M1LT0N3R2431/007-Project-Russia/blob/main/LICENSE) |
| [007FRWL-XBERecomp](https://github.com/TGP482/007FRWL-XBERecomp) by TGP482 | The DirectSound mixer's effects and Direct3D 8 calls added to `sdk/runtime/xdk/`, the fixed function positions in `gl/`, `src/game/films.cpp` and `intros.cpp` | MIT since 2026-11-05 (`9b77b30`), whose tree holds the files taken here unchanged | [its LICENSE](https://github.com/TGP482/007FRWL-XBERecomp/blob/main/LICENSE) |
| [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp) by TGP482 | The Xbox runtime the game runs on (kernel, Direct3D 8, DirectSound, XAPI), the CPU renderer, and the recompiler that makes the game's C++. In `sdk/`, from commit `99078b1` ([docs/rebase-plan.md](docs/rebase-plan.md)) | MIT | [`sdk/LICENSE`](sdk/LICENSE) |
| [libnx](https://github.com/switchbrew/libnx) | Nintendo Switch homebrew library, and the font of the start screen | ISC | [libnx's LICENSE.md](https://github.com/switchbrew/libnx/blob/master/LICENSE.md) |
| [deko3d](https://github.com/devkitPro/deko3d) by fincs | The Switch's graphics API the GPU renderer draws with (from 0.5.0) | zlib | [deko3d's LICENSE](https://github.com/devkitPro/deko3d/blob/master/LICENSE) |
| [libuam](https://github.com/averne/libuam) by averne (fincs's UAM as a library, with parts of Mesa) | Compiling the renderer's GLSL for deko3d on the console (from 0.5.0) | zlib; the Mesa parts MIT | [libuam's LICENSE](https://github.com/averne/libuam/blob/master/LICENSE) |
| [Mesa](https://mesa3d.org) 20.1, devkitPro's Switch port (`switch-mesa`) | OpenGL 4.3 and EGL for the GPU renderer, through its nouveau driver (the backup from 0.5.0) | MIT (most of it; see its license page) | [Mesa's license](https://docs.mesa3d.org/license.html), [devkitPro's mesa fork](https://github.com/devkitPro/mesa) |
| libdrm_nouveau, devkitPro's Switch port (`switch-libdrm_nouveau`) | The nouveau driver's access to the Switch's GPU | MIT | [devkitPro's libdrm_nouveau](https://github.com/devkitPro/libdrm_nouveau) |
| [newlib](https://sourceware.org/newlib/) (devkitA64) | C library | BSD-style, several authors | [newlib's COPYING.NEWLIB](https://sourceware.org/git/?p=newlib-cygwin.git;a=blob;f=COPYING.NEWLIB) |
| GCC runtime (libstdc++, libgcc; devkitA64) | C++ runtime | GPL-3.0 with the GCC Runtime Library Exception | [the exception](https://www.gnu.org/licenses/gcc-exception-3.1.html) |

libnx, deko3d, Mesa, libdrm_nouveau, newlib and the GCC runtime come from [devkitPro](https://devkitpro.org)'s
packages and libuam from its own repository (built by `tools/switch/build_libuam.sh`); none is in this repository. The LZ4 decoder in `sdk/runtime/kernel/image.cpp` is the port's own code, written from the format's
description ([LZ4 block format](https://github.com/lz4/lz4/blob/dev/doc/lz4_Block_format.md) by Yann Collet).

## In the PC tools only

Built in Docker to make the `.nro`; not part of it. CMake downloads them at the first build.

| Component | Used for | License |
|---|---|---|
| [Zydis](https://github.com/zyantific/zydis) v4.1.1 | Decoding the game's x86 code in `xbe_recomp` and `xbe_symbols` | MIT |
| [toml++](https://github.com/marzer/tomlplusplus) v3.4.0 | Reading `config/game.toml` | MIT |

## Used as references, not included

| Project | For |
|---|---|
| [XbSymbolDatabase](https://github.com/Cxbx-Reloaded/XbSymbolDatabase), [Cxbx-Reloaded](https://github.com/Cxbx-Reloaded/Cxbx-Reloaded), [xemu](https://github.com/xemu-project/xemu) | Finding the XDK's functions in `default.xbe`; how the Xbox and its GPU behave |
| [Repackinator / XboxToolkit](https://github.com/Team-Resurgent/Repackinator) by Team Resurgent | The CCI format |
| [ciso](https://github.com/antangelo/ciso) by antangelo | The CSO format |
