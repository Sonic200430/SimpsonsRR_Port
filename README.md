# The Simpsons: Road Rage on PS5

A project to build a native PS5 port of the 2001 Xbox game, made by **static
recompilation** of your own retail `default.xbe`. No emulator and no
interpreter: the game's x86 code is translated to C ahead of time and compiled
for the PS5.

This repository is the PS5 side of the project: the data probe, the build and
deploy scripts, and the engineering plan. The recompiler is an external
open-source toolkit (`xboxrecomp`, MIT). The game code and game data are never
stored here.

## Status (12 December 2026)

| Part | State |
|---|---|
| Data probe, host build | **Works.** Builds and passes its tests on a PC |
| Data probe, PS5 payload | **Cross-built ELF exists, not run.** See the note below |
| Xbox x86 to C lift | **Not started.** Needs your disc and `xboxrecomp` |
| PS5 runtime (kernel, files, memory) | **Not started** |
| PS5 graphics (D3D8 to Vulkan) | **Not started** |
| The game running | **No** |

The probe is called `rr_boot`. It reads an extracted disc folder, parses
`default.xbe`, and prints a report: title, title ID, entry point, sections,
XDK library versions, kernel imports, and the file inventory. It does not run
game code. Use it to confirm that your disc copy is complete and to see which
XDK the game was built with.

The current `build/rr_boot.elf` is a PS5 ELF cross-built with Zig's clang and
GNU ld, not with the official SDK wrapper. It has the right shape (PIE, FreeBSD
OSABI, no interpreter, SCE module imports), but **it has not run on a console**.
Rebuild it with the official SDK before you trust it:
`scripts/build_ps5_zig.sh` reproduces the fallback build, and
`scripts/build_ps5.sh` is the supported one.

## Quick start on a PC

```sh
make host
python3 tools/make_fixture.py /tmp/rr_disc   # a synthetic disc, for a first try
./build/rr_boot --data /tmp/rr_disc
```

With your own extracted disc:

```sh
./build/rr_boot --data /path/to/extracted/disc
./build/rr_boot --data /path/to/extracted/disc --json
```

Exit codes: `0` ok, `2` no `default.xbe`, `3` bad `default.xbe`, `4` no data
folder.

Run the tests with `make test`.

## Build for the PS5

Requirements: Linux (or macOS), `clang-18`, `lld-18`, `llvm-18`, `curl`,
`unzip`, and the
[ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk) binary release.
The SDK wrappers find the host LLVM tools through `llvm-config-18`.

```sh
scripts/setup_ps5_sdk.sh      # downloads SDK v0.50 into .tools/
make ps5                      # builds build/rr_boot.elf
```

The payload reads `/data/roadrage` by default. Copy your extracted disc there,
then start the payload with your ELF loader (for example
[elfldr](https://github.com/ps5-payload-dev/elfldr)).

## Upload to the console

A `192.168.x.x` address is a **local network** address. Run the upload on a
computer on the same network as the PS5; a remote machine cannot route to it.

```sh
PS5_HOST=<PS5_IP> PS5_PORT=9021 scripts/deploy.sh build/rr_boot.elf
```

or, directly:

```sh
nc -q0 <PS5_IP> 9021 < build/rr_boot.elf
```

The ELF loader listens on port 9021. It loads the ELF and starts it. Watch the
console log with a klog server on port 3232 if one is running.

## What "static recompilation" means

1. Extract `default.xbe` and the data files from your disc.
2. Disassemble the x86 code and find every function.
3. Translate every function to C.
4. Compile the C for the PS5 and link it to a runtime that replaces the Xbox
   kernel, Direct3D 8, DirectSound and the gamepad.
5. Run it. The game's own logic executes as PS5 code.

Stage 1 is the probe in this repository. Stages 2 and 3 are done by
`xboxrecomp`. Stage 4 is the work this repository plans. See
[docs/PLAN.md](docs/PLAN.md).

## The hard parts, in plain words

- **Graphics.** Road Rage uses Direct3D 8 from the 2001 Xbox toolkit. The PS5
  has Vulkan, not Direct3D 8. The fixed-function lighting and texture stages
  must become shaders. This is the largest job.
- **The Xbox GPU.** Early Xbox games talk to the NVIDIA NV2A chip through
  command buffers inside the executable. The runtime must either translate
  those commands to Vulkan or replace the game's Direct3D device at the API
  level. Both are possible. The plan recommends the API-level replacement.
- **Memory.** The game expects 64 MiB of memory at fixed low addresses. The PS5
  runs 64-bit code with address-space randomisation. The runtime needs a
  guest-memory layer.
- **Timing.** Xbox games assume a 733 MHz Pentium III and a 60 Hz display. A
  modern CPU is much faster; the runtime must keep game logic on a fixed clock.

## Facts this plan uses

- The Xbox executable format is XBE. Entry point and kernel thunk address are
  XOR-encoded. The certificate holds the title name and title ID. Source:
  [xboxdevwiki](https://xboxdevwiki.net/Xbe).
- `xboxrecomp` is an MIT-licensed, title-agnostic static recompiler for the
  original Xbox. It has a Windows runtime and POSIX hosts (SDL2 + OpenGL), and
  it does not have a PS5 target. Source:
  [sp00nznet/xboxrecomp](https://github.com/sp00nznet/xboxrecomp).
- A separate Road Rage recompilation exists
  ([Qilin1066](https://github.com/Qilin1066/SimsponsRoadRage--QilinRecomp)).
  It is **all rights reserved**, so this project does not copy it. It reports
  XDK 4034, 12,322 functions and 494,978 reachable instructions. Those numbers
  are useful as a cross-check, not as code.
- The PS5 homebrew SDK builds ELF payloads for `x86_64-sie-ps5`. The loader
  accepts ELFs on port 9021. Source:
  [ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk).
- PS5 graphics for homebrew: a CPU framebuffer through `libSceVideoOut` works;
  a community Vulkan 1.4 driver (Mesa RADV) exists and presents through
  `VK_KHR_display`. Source:
  [PS5_Vulkan](https://github.com/mihawk-99/PS5_Vulkan).
- A playable **GameCube decompilation** port exists for the PS Vita
  ([elmnt22/vita-roadrage](https://github.com/elmnt22/vita-roadrage)). It is
  not the Xbox version and it is not a static recompilation, but its engine
  knowledge is useful.

## No game data

This repository contains no game code, no game data and no Sony code. You need
your own copy of the game. Keep the extracted files out of git: `.gitignore`
already excludes `default.xbe`, `*.rcf`, `*.p3d`, `*.bik`, `*.xmv`, `game/` and
`gen/`.

## Documents

- [docs/PLAN.md](docs/PLAN.md): architecture, milestones, risks, effort.
- [docs/PS5.md](docs/PS5.md): the console, the SDK, video, audio, input, deploy.
- [docs/RECOMP.md](docs/RECOMP.md): the lift pipeline and runtime integration.
- [docs/ROADRAGE.md](docs/ROADRAGE.md): verified game facts and prior work.
