#!/usr/bin/env bash
# Lift your retail default.xbe to C with xboxrecomp (MIT).
# The generated code is game-derived: it stays in gen/ and is never committed.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
XBE="${1:-${RR_XBE:-}}"
TOOLKIT="${XBOXRECOMP_DIR:-$ROOT/third_party/xboxrecomp}"
PIN="${XBOXRECOMP_PIN:-v0.18.0}"
OUT="${RR_GEN_DIR:-$ROOT/gen}"
WORK="$ROOT/game/default.xbe"
PY="$ROOT/.venv/bin/python"

if [ -z "$XBE" ]; then
    echo "usage: $0 /path/to/default.xbe" >&2
    echo "or set RR_XBE." >&2
    exit 2
fi
[ -f "$XBE" ] || { echo "error: $XBE does not exist" >&2; exit 2; }

if [ ! -d "$TOOLKIT/.git" ]; then
    echo "Cloning xboxrecomp $PIN ..."
    mkdir -p "$(dirname "$TOOLKIT")"
    git clone --depth 1 --branch "$PIN" https://github.com/sp00nznet/xboxrecomp.git "$TOOLKIT"
fi

if [ ! -x "$PY" ]; then
    python3 -m venv "$ROOT/.venv"
fi
"$PY" -m pip -q install --upgrade pip
"$PY" -m pip -q install capstone

mkdir -p "$ROOT/game" "$OUT"
cp "$XBE" "$WORK"
ANALYSIS="$ROOT/game/default_analysis.json"

cd "$TOOLKIT"
echo "1/3 parsing"
"$PY" -m tools.xbe_parser "$WORK" --json "$ANALYSIS"
echo "2/3 disassembling"
"$PY" -m tools.disasm "$WORK" --text-only
echo "3/3 lifting"
"$PY" -m tools.recomp "$WORK" --all --split 250 --gen-dir "$OUT"

echo
echo "Generated C is in $OUT"
echo "Next: read docs/RECOMP.md step 5 and create a game project."
