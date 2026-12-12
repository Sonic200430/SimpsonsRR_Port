#!/usr/bin/env bash
# Build build/rr_boot.elf with the public PS5 payload SDK.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export PS5_PAYLOAD_SDK="${PS5_PAYLOAD_SDK:-$ROOT/.tools/ps5-payload-sdk}"

if [ ! -x "$PS5_PAYLOAD_SDK/bin/prospero-clang" ]; then
    echo "error: no SDK at $PS5_PAYLOAD_SDK" >&2
    echo "Run scripts/setup_ps5_sdk.sh first." >&2
    exit 2
fi

for tool in clang-18 lld-18 llvm-config-18; do
    command -v "$tool" >/dev/null 2>&1 || {
        echo "error: $tool is not on PATH (sudo apt install clang-18 lld-18 llvm-18)" >&2
        exit 2
    }
done

make -C "$ROOT" ps5
echo
echo "Built: $ROOT/build/rr_boot.elf"
echo "Upload it with:"
echo "  PS5_HOST=192.168.0.137 PS5_PORT=9021 scripts/deploy.sh build/rr_boot.elf"
