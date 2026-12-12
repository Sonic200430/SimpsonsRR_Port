#!/usr/bin/env python3
"""Make a small synthetic extracted-disc folder.

The folder has the same shape as an extracted Xbox disc (default.xbe plus game
folders). It contains no game code and no game data. Use it to try the probe
before you copy your own disc:

    python3 tools/make_fixture.py /tmp/rr_disc
    ./build/rr_boot --data /tmp/rr_disc
"""

from __future__ import annotations

import argparse
import os
import struct

BASE = 0x00010000
IMAGE_SIZE = 0x2000
HEADER_SIZE = 0x400
CERT = 0x180
SECTION_TABLE = 0x2A0
NAME_OFFSETS = (0x320, 0x330)
LIBS = 0x340
THUNKS = 0x370

SECTIONS = (
    (".text", 0x00011000, 0x200, 0x1000, 0x200, 0x6),
    (".rdata", 0x00012000, 0x100, 0x1200, 0x100, 0x2),
)


def build_xbe(
    title: str = "The Simpsons: Road Rage",
    title_id: int = 0x45410017,
    ordinals: tuple[int, ...] = (1, 2, 3),
) -> bytes:
    b = bytearray(IMAGE_SIZE)

    def w32(off: int, value: int) -> None:
        struct.pack_into("<I", b, off, value & 0xFFFFFFFF)

    def w16(off: int, value: int) -> None:
        struct.pack_into("<H", b, off, value & 0xFFFF)

    b[0:4] = b"XBEH"
    w32(0x104, BASE)
    w32(0x108, HEADER_SIZE)
    w32(0x10C, 0x3000)
    w32(0x110, 0x180)
    w32(0x118, BASE + CERT)
    w32(0x11C, len(SECTIONS))
    w32(0x120, BASE + SECTION_TABLE)
    w32(0x128, 0x00011040 ^ 0xA8FC57AB)
    w32(0x158, (BASE + THUNKS) ^ 0x5B6D40B6)
    w32(0x160, 2)
    w32(0x164, BASE + LIBS)

    # Certificate: size, timestamp, title id, UTF-16 title, media, region.
    w32(CERT + 0x00, 0x118)
    w32(CERT + 0x04, 0)
    w32(CERT + 0x08, title_id)
    encoded = title.encode("utf-16-le")[:80]
    b[CERT + 0x0C : CERT + 0x0C + len(encoded)] = encoded
    w32(CERT + 0x9C, 0x2)
    w32(CERT + 0xA0, 0x1)

    for i, (name, va, vsize, raw, raw_size, flags) in enumerate(SECTIONS):
        off = SECTION_TABLE + i * 0x38
        w32(off + 0x00, flags)
        w32(off + 0x04, va)
        w32(off + 0x08, vsize)
        w32(off + 0x0C, raw)
        w32(off + 0x10, raw_size)
        w32(off + 0x14, BASE + NAME_OFFSETS[i])

    b[NAME_OFFSETS[0] : NAME_OFFSETS[0] + 6] = b".text\0"
    b[NAME_OFFSETS[1] : NAME_OFFSETS[1] + 7] = b".rdata\0"

    # Library versions: D3D 1.0.4034.0 and DSOUND 1.0.3936.0.
    for i, (name, build) in enumerate((("D3D", 4034), ("DSOUND", 3936))):
        off = LIBS + i * 0x10
        b[off : off + 8] = name.encode("ascii").ljust(8, b"\0")
        w16(off + 0x08, 1)
        w16(off + 0x0A, 0)
        w16(off + 0x0C, build)
        w16(off + 0x0E, 0)

    # Kernel thunks: 4-byte slots holding ordinal | 0x80000000.
    for i, ordinal in enumerate(ordinals):
        w32(THUNKS + i * 4, 0x80000000 | ordinal)
    w32(THUNKS + len(ordinals) * 4, 0)

    b[0x1000:0x1200] = b"\x90" * 0x200
    b[0x1200:0x1300] = b"\xCC" * 0x100
    return bytes(b)


def make_disc(root: str) -> None:
    os.makedirs(root, exist_ok=True)
    os.makedirs(os.path.join(root, "art"), exist_ok=True)
    os.makedirs(os.path.join(root, "movies"), exist_ok=True)
    os.makedirs(os.path.join(root, "sound"), exist_ok=True)
    with open(os.path.join(root, "default.xbe"), "wb") as f:
        f.write(build_xbe())
    with open(os.path.join(root, "art", "homer.rcf"), "wb") as f:
        f.write(b"RCF\0" + bytes(1000))
    with open(os.path.join(root, "movies", "intro.bik"), "wb") as f:
        f.write(b"BIK\0" + bytes(2000))
    with open(os.path.join(root, "sound", "theme.wav"), "wb") as f:
        f.write(b"RIFF" + bytes(3000))
    with open(os.path.join(root, "readme.txt"), "w", encoding="ascii") as f:
        f.write("synthetic disc for rr_boot\n")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", help="folder to create")
    args = parser.parse_args()
    make_disc(args.folder)
    print(args.folder)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
