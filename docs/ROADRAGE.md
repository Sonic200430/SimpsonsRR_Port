# The Simpsons: Road Rage, facts

## The game

- Developer: Radical Entertainment.
- Publisher: Fox Interactive / Electronic Arts.
- Release: Xbox in North America in late 2001 (sources give 27 October and
  1 December), Europe in March 2002. Also on PlayStation 2 and GameCube.
- Genre: a Crazy Taxi-style driving game. Pick up a passenger, drive to the
  destination before the timer runs out.
- Engine: Radical's Pure3D, the same engine family as The Simpsons: Hit & Run.
  File chunks use the P3D format; the Xbox release stores assets in `.rcf`
  archives, with `art`, `movies` and `sound` folders on the disc.
- Xbox disc: `default.xbe`, USA serial EA-019. The executable's internal name is
  "Simpsons Road Rage" in the 2001 prototype.

Sources:
[redump](http://redump.org/disc/50459),
[MobyGames](https://www.mobygames.com/game/5569/the-simpsons-road-rage),
[Hidden Palace](https://hiddenpalace.org/The_Simpsons:_Road_Rage_(Aug_28,_2001_prototype)),
[Pure3D](https://github.com/handsomematt/Pure3D).

## The executable

Expected, to be confirmed with `rr_boot` on a retail disc:

| Item | Expected |
|---|---|
| File | `default.xbe` |
| Base address | `0x00010000` |
| XDK Direct3D version | 4034 (third-party analysis) |
| XDK DirectSound version | 3936 (third-party analysis) |
| Sections | `.text`, `.rdata`, `.data`, `D3D`, `DSOUND`, `XPP`, ... |
| Kernel imports | 100 to 200 ordinals |
| Functions | about 12,300 |
| Reachable instructions | about 495,000 |
| Movies | Bink (`.bik`) |

The counts come from the Qilin recompilation's published analysis. They are a
useful expectation, not a guarantee for every regional build.

## Why this game is a good target

- No Xbox Live requirement. Offline play is the whole game.
- One executable, no demand-loaded code sections expected.
- A well-known engine with a modding community.
- A different platform's decompilation exists (GameCube, see below), so engine
  behaviour is documented.
- The game is small enough for one person to bring up.

## Why it is hard

- Launch-era XDK: Direct3D 8 is statically linked. The runtime must deal with
  the game's own D3D8 copy, not with a clean API boundary.
- Fixed-function lighting and texture stages: Vulkan has no fixed-function
  pipeline, so every state combination needs a shader.
- The Xbox GPU is an NVIDIA NV2A, not an AMD RDNA2 part. Command translation is
  not one-to-one.
- Xbox audio uses ADPCM voices and a hardware mixer.

## Prior work

| Project | Method | State | Licence | Use here |
|---|---|---|---|---|
| [QilinRecomp](https://github.com/Qilin1066/SimsponsRoadRage--QilinRecomp) | Xbox static recomp to C++23, Vulkan | Reaches a race headless; not played through | All rights reserved | Reference only. Do not copy |
| [vita-roadrage](https://github.com/elmnt22/vita-roadrage) | GameCube decompilation in C++ | Playable on PS Vita | Check the repository | Engine knowledge only; not the Xbox build |
| [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) | Title-agnostic Xbox static recomp to C | Toolkit, used by many ports | MIT | The lifter for this project |
| [xboxrecomp ports](https://github.com/sp00nznet/xboxrecomp#projects-using-this-toolkit) | Various | Playable titles exist | Mixed | Patterns to follow |

There is no public source-level decompilation of the Xbox version that this
project can reuse under a free licence. That is why the plan is a fresh lift.

## What to copy from your disc

Extract the full disc. Keep:

- `default.xbe`
- `.rcf` archives
- `art/`, `movies/`, `sound/` (or whatever folder names your build uses)
- any `.ini`, `.txt` or `.cfg` files at the root

Then run:

```sh
./build/rr_boot --data /path/to/extracted/disc
```

The report tells you the title ID, the entry point, the XDK libraries and the
file counts. If the title ID is not `0x4541xxxx` (EA) or `0x4649xxxx` (Fox
Interactive), check that you extracted the right disc.
