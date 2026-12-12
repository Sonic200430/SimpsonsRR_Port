#!/usr/bin/env bash
# Download the public PS5 payload SDK into .tools/ps5-payload-sdk.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SDK_DIR="${PS5_PAYLOAD_SDK:-$ROOT/.tools/ps5-payload-sdk}"
VERSION="${PS5_SDK_VERSION:-v0.50}"
URL="${PS5_SDK_URL:-https://github.com/ps5-payload-dev/sdk/releases/download/$VERSION/ps5-payload-sdk.zip}"

if [ -x "$SDK_DIR/bin/prospero-clang" ]; then
    echo "SDK already installed: $SDK_DIR"
else
    command -v curl >/dev/null || { echo "error: curl is required" >&2; exit 2; }
    command -v unzip >/dev/null || { echo "error: unzip is required" >&2; exit 2; }
    mkdir -p "$ROOT/.tools"
    tmp="$(mktemp -d)"
    trap 'rm -rf "$tmp"' EXIT
    echo "Downloading $URL"
    curl -fL "$URL" -o "$tmp/sdk.zip"
    unzip -q "$tmp/sdk.zip" -d "$ROOT/.tools"
    rm -rf "$SDK_DIR"
    mv "$ROOT/.tools/ps5-payload-sdk" "$SDK_DIR"
    echo "Installed: $SDK_DIR"
fi

missing=0
for tool in clang-18 lld-18 llvm-config-18; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "warning: $tool is not on PATH" >&2
        missing=1
    fi
done
if [ "$missing" -ne 0 ]; then
    echo "Install the host tools, for example: sudo apt install clang-18 lld-18 llvm-18" >&2
    echo "The SDK wrappers use these host binaries." >&2
fi

echo
echo "Use it with:"
echo "  export PS5_PAYLOAD_SDK=$SDK_DIR"
echo "  make ps5"
