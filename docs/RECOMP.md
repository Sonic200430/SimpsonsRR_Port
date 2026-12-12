# From the Xbox disc to C

The recompiler is [xboxrecomp](https://github.com/sp00nznet/xboxrecomp), MIT
licensed. This repository pins `v0.18.0` and wraps the commands in
`scripts/lift.sh`. Read the toolkit's own documentation for the full detail.

## 1. Extract the disc

Use `extract-xiso` or `xdvdfs` on your own disc image. You get:

```
default.xbe
art/         (RCF archives and textures)
movies/      (BIK video)
sound/       (music and speech)
...
```

Keep the extracted folder outside git. `rr_boot` checks the folder and the XBE
header before you spend time on the lift.

## 2. Parse the XBE

```sh
python3 -m tools.xbe_parser game/default.xbe --json game/default_analysis.json
```

The JSON must sit next to the XBE with the `_analysis.json` suffix. The next
step reads it. It contains the section map, the entry point, the kernel imports
and the XDK library versions.

For Road Rage, expect section names such as `.text`, `.rdata`, `.data`, `D3D`,
`DSOUND`, `XPP` and possibly `XMV` or `BINK`. The `D3D` section is the
statically linked Direct3D 8 library. The `DSOUND` section is DirectSound. The
game's own code is in `.text`.

## 3. Disassemble

```sh
python3 -m tools.disasm game/default.xbe --text-only
```

This finds functions, builds control-flow graphs, and writes
`tools/disasm/output/functions.json`, `xrefs.json` and `strings.json`.

## 4. Lift to C

```sh
python3 -m tools.recomp game/default.xbe --all --split 250 --gen-dir gen
```

`--split 250` keeps each generated file near 250 functions. Larger values make
one enormous C file that compilers handle slowly or not at all. The output
includes `recomp_dispatch.c`, `recomp_funcs.h` and `recomp_types.h`. Keep `gen/`
out of git: it is derived from the game.

An unhandled instruction lifts to a bare comment with its mnemonic. Grep for
those comments to find the gaps. Segment prefixes and rare x87/SSE forms are
where they cluster.

## 5. Build a game project

The toolkit builds libraries only. Copy `templates/new-game` to a new folder,
set the project name and the toolkit path, set the entry point and the XBE
path, then build. On Linux the runtime uses SDL2 and OpenGL; install the
development packages listed in the toolkit README.

At this point the goal is a **headless boot**: the game's own code starts,
opens files, creates threads and reaches its main loop. Rendering can wait.

## 6. Fill in the runtime

- **Kernel ordinals.** Every import has a bridge, a documented stub or a data
  export. A silent return of zero hides bugs; log every unimplemented call.
- **Indirect calls.** Virtual calls and function pointers are the hard 10%.
  Keep the ICALL trace ring buffer on and resolve each miss.
- **Files.** The game opens paths like `D:\art\...`. The runtime maps them into
  the extracted folder. Case-insensitive lookup matters on Linux.
- **Threads.** The Xbox kernel's threads become host threads with guest thread
  objects. Test with one guest thread first, then enable more.
- **Memory.** Reproduce the 64 MiB layout. Watch for writes outside the image.

## 7. Render on a PC first

`xboxrecomp` has a Direct3D 11 back end (Windows) and an OpenGL 3.3 back end
(Linux/macOS). Use one of them to validate the lift before touching the PS5.
If the menus and a race render there, the game code is correct and the
remaining work is the PS5 back end.

## 8. The PS5 back end

Two options, as described in [PLAN.md](PLAN.md):

- **API-level D3D8 replacement.** Find the game's D3D8 device. Implement its
  methods with Vulkan. Fixed-function states become shader variants. This is
  the smaller surface and the recommended path.
- **NV2A push-buffer translation.** Keep the game's D3D8 library, translate
  the NV2A commands it produces. More faithful, much more code.

Either way, write the back end once as a portable Vulkan renderer. On Linux it
uses a normal swapchain; on the PS5 it uses `VK_KHR_display` through the
community driver. Debug on Linux, then port the window-system code.

## Testing

- The toolkit's own unit tests need no game files.
- The conformance suite assembles snippets, lifts them, and checks the lifted
  C against the real CPU. Use it when you touch the lifter.
- Keep a scripted headless run (`--virtual-time` in the Qilin project is a good
  idea) so a regression is reproducible frame by frame.

## Road Rage specifics

- XDK 4034 for Direct3D and 3936 for DirectSound (reported by the Qilin
  recompilation; confirm with `rr_boot` on your disc).
- About 12,000 functions and 495,000 reachable instructions (same source).
- One known reimplementation reaches a race headlessly and renders through
  Vulkan, but nobody has completed a full play session in public. Treat the
  game as unproven and build up from the entry point.
- The game's engine is Radical's Pure3D, the same family as The Simpsons: Hit &
  Run. The Hit & Run modding community documents the chunk format. The game
  still does its own file I/O; the port only needs to return the bytes.
