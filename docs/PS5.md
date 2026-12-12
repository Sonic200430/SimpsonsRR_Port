# The PS5 side

Notes for this project. They describe what the console and the public homebrew
toolchain provide. They are not an exploit or jailbreak guide.

## What you need

- A PS5 with homebrew enabled, and an ELF loader listening on TCP port 9021
  ([elfldr](https://github.com/ps5-payload-dev/elfldr), websrv, or a payload
  manager that includes one).
- A Linux or macOS build machine with `clang-18`, `lld-18`, `llvm-18`, `curl`
  and `unzip`. The SDK wrappers call `llvm-config-18`.
- The [ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk) release
  (v0.50 at the time of writing). It provides the sysroot, the SCE import
  stubs, and the `prospero-clang` / `prospero-lld` wrappers.

```sh
sudo apt install clang-18 lld-18 llvm-18    # Debian or Ubuntu
scripts/setup_ps5_sdk.sh
make ps5
```

The current `build/rr_boot.elf` was cross-built with Zig's clang and GNU ld,
because the build machine had no `clang-18`. It has the right shape but has not
run on a console. Rebuild it with the official SDK on your machine before you
trust it. `scripts/build_ps5_zig.sh` reproduces the fallback build and prints a
warning; do not treat its output as a supported binary.

The build target is `x86_64-sie-ps5`. The output is an ELF, not a packaged
title. The loader starts it as a user process. The SDK's C library and startup
code are GPLv3+; a statically linked payload is therefore effectively
GPLv3+ if you distribute it.

## Upload and logs

The loader reads an ELF from port 9021:

```sh
PS5_HOST=<PS5_IP> PS5_PORT=9021 scripts/deploy.sh build/rr_boot.elf
# or
nc -q0 <PS5_IP> 9021 < build/rr_boot.elf
```

A `192.168.x.x` address is local. Run the command on a computer on the same
network as the console. A remote machine cannot route to it.

`printf` from a payload usually goes to the console log. A klog server on port
3232 shows it, and `dmesg`-style tools can capture it. If your loader starts
payloads without a console, write the report to a file instead:
`rr_boot --report /data/roadrage/report.txt`.

## Video

There is no Sony graphics SDK in homebrew. Two public paths exist.

### 1. CPU framebuffer through libSceVideoOut

This is the proven path for homebrew (the SDL2 port uses it). The console
accepts a **tiled** RGBA8 surface, not a linear one. A 1080p buffer is about
8.3 MiB. You register two or three buffers, write pixels with the tiled address
function, then call `sceVideoOutSubmitFlip` and `sceVideoOutWaitVblank`.

Use this for the first milestone: menus, a test card, video playback, and a
first slow 3D frame. It needs no GPU driver.

Caveats:
- Only tiled RGBA8 sRGB worked in public tests.
- The exact attribute call differs between firmware generations
  (`sceVideoOutSetBufferAttribute` vs `sceVideoOutSetBufferAttribute2`).
- Buffers should come from direct memory for the GPU to see them reliably.

### 2. Vulkan through the community driver

[PS5_Vulkan](https://github.com/mihawk-99/PS5_Vulkan) builds Mesa RADV with a
PS5 winsys. It reports Vulkan 1.4, presents through `VK_KHR_display` on the
console's VideoOut, and runs real titles (vkQuake, RetroArch, a Switch
emulator). It is GPL-3.0 and is a separate project. You link its archives and
ship its licence notices. It is not a Sony product and it is not conformance
tested.

Use this for the game renderer once the CPU path works.

A third option is the pacbrew SDL2 port, which wraps VideoOut and audio. It is
useful for tools and simple apps. It does not remove the need for a renderer
for the game.

## Audio

`libSceAudioOut` gives a small number of output ports. Open a stereo port at
48 kHz with S16 samples, fill a buffer, and call `sceAudioOutOutput`. The call
blocks until the port can take more. Mix the game's DirectSound voices on one
thread and feed the port from a ring buffer. The Xbox APU's ADPCM voices need a
decoder; `xboxrecomp` has one.

## Input

`libScePad` opens the DualSense for a user ID and returns 120-byte state
records: buttons, two sticks, two triggers, and a timestamp. Read at 250 Hz,
map to the Xbox pad layout, and expose the same state the game's XAPI expects.
Rumble goes back through `scePadSetVibration`.

## Memory

- Normal payload heap: `malloc`, small.
- Large or GPU-visible buffers: direct memory
  (`sceKernelAllocateDirectMemory`, `sceKernelMapDirectMemory`).
- The Xbox guest expects 64 MiB at `0x00010000`. Test a fixed low mapping early.
  If the PS5 refuses it, use a translation layer: keep guest addresses as
  32-bit integers and translate on every access. Slower, but portable.

## Timing and frame pacing

The Xbox game logic expects 60 Hz. Do not tie physics to the render rate. Run
logic at a fixed step, render as fast as the display allows, and use
`sceVideoOutWaitVblank` for presentation. Use `CLOCK_MONOTONIC` for the guest
clock. Expect to tune the timing of the audio thread and the file loader.

## Licences and clean-room rules

- The SDK's C library and startup code are GPLv3+. Keep the licence notices in
  a distributed payload.
- `PS5_Vulkan` is GPL-3.0. Link it as a separate component and keep its notices.
- No Sony code, keys or firmware files go in this repository.
- No game code or game data goes in this repository.
