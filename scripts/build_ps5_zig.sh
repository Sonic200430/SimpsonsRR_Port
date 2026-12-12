#!/usr/bin/env bash
# Fallback PS5 build: Zig's clang for the objects, GNU ld for the link.
#
# This is NOT the supported build. It exists because the development machine
# may not have clang-18/lld-18. The output has the expected shape but has not
# been run on a console. Use scripts/build_ps5.sh for anything you trust.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SDK="${PS5_PAYLOAD_SDK:-$ROOT/.tools/ps5-payload-sdk}"
PY="$ROOT/.venv/bin/python"
OBJ="$ROOT/build/zig-obj"
OUT="$ROOT/build/rr_boot.elf"

if [ "$(uname -s)" != "Linux" ]; then
    echo "error: the fallback needs GNU ld and elfedit (Linux)" >&2
    exit 2
fi
[ -x "$SDK/bin/prospero-clang" ] || {
    echo "error: no SDK at $SDK" >&2
    echo "Run scripts/setup_ps5_sdk.sh first." >&2
    exit 2
}
for tool in ld elfedit; do
    command -v "$tool" >/dev/null 2>&1 || { echo "error: $tool is missing" >&2; exit 2; }
done

if [ ! -x "$PY" ]; then
    python3 -m venv "$ROOT/.venv"
fi
"$PY" -m pip -q install ziglang

rm -rf "$OBJ"
mkdir -p "$OBJ" "$ROOT/build"
for src in src/rr_xbe.c src/rr_scan.c src/rr_report.c src/main.c; do
    "$PY" -m ziglang cc -target x86_64-freebsd -c -O2 -std=c11 -fPIE \
        -DRR_PS5=1 -isysroot "$SDK" -isystem "$SDK/target/include" \
        -fno-stack-protector -fno-plt -I"$ROOT/include" \
        -o "$OBJ/$(basename "$src" .c).o" "$ROOT/$src"
done

ld -pie -m elf_x86_64 --no-dynamic-linker -o "$OUT" -e _start \
    --allow-shlib-undefined "$SDK/target/lib/crt1.o" "$OBJ"/*.o \
    -L"$SDK/target/lib" -lkernel_web -lSceLibcInternal -lSceNet -lc
elfedit --output-osabi FreeBSD "$OUT"

file "$OUT"
echo
echo "warning: fallback build. It has not run on a console."
echo "Rebuild with scripts/build_ps5.sh before you trust it."
