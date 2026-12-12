# Plan

Goal: play The Simpsons: Road Rage (Xbox, 2001) on a jailbroken PS5, from the
retail disc, with the game's own logic compiled as native PS5 code.

This is a large project. This document divides it into milestones with a clear
exit test for each one. The estimates assume one experienced developer working
part time. They are estimates, not promises.

## Architecture

```
  your disc (ISO)
        |
        v
  extract-xiso / xdvdfs  ->  default.xbe + data files (RCF, BIK, ...)
        |
        v
  xboxrecomp (MIT)       ->  C source for every game function
  parser, disasm, lifter     plus section map and kernel imports
        |
        v
  xboxrecomp runtime libraries (MIT, reused)
    xbox_kernel   memory, threads, files, sync, EEPROM
    xbox_dsound   DirectSound buffers and the 48 kHz mixer
    xbox_apu      MCPX audio processor
    xbox_input    Xbox gamepad state
    xbox_video    FMV playback
  PS5 layer (this repo, new)
    PS5 window, input, audio output, file paths
    Vulkan 1.3 back end for xbox_d3d8 (D3D8 state -> shaders)
        |
        v
  rr_boot.elf  ->  ELF loader (port 9021)  ->  PS5
```

`rr_boot` today is only the probe. The rest is the plan.

The important split: the kernel, DirectSound, APU, input and video libraries
already exist in `xboxrecomp` and are MIT licensed. Reuse them. The new code is
the PS5 platform layer and a Vulkan back end for `xbox_d3d8`, whose current
back ends are Direct3D 11 (Windows) and OpenGL 3.3 (POSIX).

## Decisions

### Recompiler: xboxrecomp, pinned

`xboxrecomp` is MIT-licensed, title-agnostic, and current. It already handles
the XBE, function discovery, indirect calls, the NV2A push buffer and a D3D8
layer. It runs on Linux, which is this project's build host.

It does **not** target the PS5. Its graphics back ends are Direct3D 11 (Windows)
and OpenGL 3.3 (POSIX). The PS5 needs Vulkan. We add a Vulkan back end; we do
not fork the lifter.

The Road Rage-specific project by Qilin1066 has a Vulkan renderer, but its
licence is "all rights reserved". We do not copy it. We can read its published
analysis as a cross-check. If its author grants a licence later, that decision
can change.

### Graphics: replace the Direct3D 8 device, not the GPU

Road Rage is a 2001 title built with XDK 4034. Direct3D 8 is statically linked
into the executable (the `D3D` section), and it drives the NV2A through a push
buffer. There are two ways to render it on the PS5:

1. **Translate NV2A commands to Vulkan.** Keeps the game's D3D8 library intact.
   This is what `xboxrecomp` does with its D3D11 and OpenGL back ends. It needs
   NV2A register and shader translation, and it is a lot of work.
2. **Replace the D3D8 device at the API boundary.** The game calls
   `IDirect3DDevice8` methods. Point those methods at a Vulkan implementation.
   Fixed-function state becomes generated shaders. This removes the NV2A layer
   from the path.

Recommendation: **option 2**, because the PS5 renderer is new in either case,
and option 2 has a much smaller surface. It matches what the existing Road Rage
port does. The cost is finding the device vtable and the internal D3D8 entry
points in the lifted binary.

Fallback: option 1 via `xboxrecomp`'s NV2A executor, with a Vulkan back end
under it. More faithful, more work.

### Video output: two steps

1. **Bring-up:** a CPU framebuffer through `libSceVideoOut`. The proven payload
   path. 1920x1080 tiled RGBA8. Enough for menus, loading screens, video and a
   first 3D frame at low frame rate.
2. **Playable:** Vulkan through the community RADV driver (`VK_KHR_display`).
   The driver is GPL-3.0 and is separate from this repository.

Do not start with Vulkan. A black screen with no log is much harder to debug
than a slow picture.

### Guest memory

The game is linked at `0x00010000` and expects 64 MiB. The runtime has two
options:

- Map the guest image at its original low addresses (`mmap` with `MAP_FIXED`).
  Fast, but the PS5 may refuse low fixed mappings and ASLR complicates it.
- Allocate one 64 MiB buffer and translate guest addresses in the runtime.
  Portable, slower, needs care in every pointer use.

Start with the fixed mapping on the PC, test it on the PS5 early (milestone 1),
and fall back to a translation layer if the console refuses the mapping.

### Sound

DirectSound buffers are mixed in software, as `xboxrecomp` already does. Output
48 kHz stereo S16 through `libSceAudioOut`. Xbox ADPCM voices need a decoder;
`xboxrecomp` has one.

### Input

Read the DualSense with `libScePad` at 250 Hz. Map it to the Xbox pad layout.
Keep the mapping in one table so it is easy to change.

## Milestones

### M0: data probe (this repository)

Exit test: `rr_boot` on the console prints `status ok`, the correct title ID,
the XDK library versions and the file count for the real disc.

Work: build the payload, copy the disc to `/data/roadrage`, run it, read the
log. If the payload does not start, fix the SDK/toolchain first.

**State: code and host tests done. Console run pending.**

### M1: lift and boot headless on a PC

Exit test: the recompiled game reaches its main loop on Linux with no graphics,
for 60 seconds, with no unresolved indirect call and no crash. A log shows the
guest threads and the files it opens.

Work:
- Run `scripts/lift.sh` with the retail XBE.
- Create the game project from `xboxrecomp`'s `templates/new-game`.
- Fill in kernel ordinals that Road Rage imports.
- Chase indirect calls with the ICALL trace.

Estimate: 2 to 4 weeks.

### M2: render on a PC

Exit test: the title screen and one race render on Linux through
`xboxrecomp`'s OpenGL back end.

Work: D3D8/NV2A gaps, texture formats, fixed-function state, the game's movie
player. This validates the lift before any PS5 graphics work.

Estimate: 4 to 8 weeks.

### M3: PS5 window and input

Exit test: a 1080p test pattern from the runtime, the DualSense state on screen,
and 1 second of game audio.

Work: `libSceVideoOut` tiled framebuffer, `libScePad`, `libSceAudioOut`, file
paths, timing. This is mostly plumbing, but it must be done on the console.

Estimate: 1 to 2 weeks.

### M4: D3D8 to Vulkan on the PS5

Exit test: one race renders at 30 fps or better at 1080p on the console.

Work: Vulkan device and swapchain through `VK_KHR_display`, shader generation
for fixed-function state, texture upload and unswizzling, render targets,
depth, blending. Start with the PC Vulkan back end (same code, different WSI),
so most debugging happens off-console.

Estimate: 6 to 12 weeks. This is the critical path.

### M5: playable

Exit test: a full race can be started and finished, with sound, saving and no
game-breaking bug.

Work: menus, HUD, audio mixing, save files, FMV, controller mapping, frame
pacing.

Estimate: 3 to 6 weeks.

## First ten tasks

1. Run `rr_boot` on the console; confirm the toolchain and the disc.
2. Run `scripts/lift.sh`; record function count, `.text` size and kernel imports.
3. Build `xboxrecomp` on Linux; run its tests.
4. Create the game project; boot the entry point.
5. Add a log for every kernel ordinal Road Rage imports; stub the rest.
6. Get the game's main loop running headless.
7. **Spike, time-boxed to three days:** find the D3D8 device creation and its
   method table in the lifted binary, and measure how hard an API-level
   replacement is. Decide: API-level replacement or NV2A translation.
8. Write a null D3D8 device; confirm the game reaches a frame boundary.
9. Add the PC Vulkan renderer behind that device.
10. Port the renderer to the PS5 with `VK_KHR_display`.

If task 7 shows the device table is hard to find, take the NV2A path and reuse
`xboxrecomp`'s push-buffer executor. Do not stay undecided into M4.

## Risks

| Risk | Effect | Response |
|---|---|---|
| The D3D8 device method table is hard to locate | The recommended path stalls | Time-box the spike (task 7); fall back to the NV2A executor |
| D3D8 fixed-function translation is larger than expected | M4 slips | Reuse `xboxrecomp`'s state tracking; start with one track and one car |
| PS5 refuses low fixed memory mappings | Rework of every guest pointer | Test in M0; keep the translation-layer option |
| PS5 Vulkan driver gaps | Rendering bugs | Test the driver with its own samples first; report gaps upstream |
| Road Rage uses self-modifying or generated code | Lifter misses code | Check for code writes; use `xboxrecomp`'s byte-coverage report |
| Game data format (RCF, Pure3D) is not understood | Missing assets | The format is documented by the Hit & Run modding community; the game reads it, we only need file I/O |
| Legal | Project takedown | No game data, no Sony code, no copied port code; users supply their disc |

## What not to do

- Do not start with Vulkan on the console. Bring up video and logs first.
- Do not port the whole runtime to Vulkan before the PC path renders.
- Do not copy code from the Qilin recompilation or from Sony. Their licences do
  not allow it.
- Do not commit game files or generated game code.
