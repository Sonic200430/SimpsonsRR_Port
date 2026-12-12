#!/usr/bin/env bash
# Send a payload ELF to an ELF loader on a jailbroken PS5.
# Run this on a computer on the same local network as the console.
set -euo pipefail

usage() {
    echo "usage: $0 ELF [HOST] [PORT]" >&2
    echo "  or set PS5_HOST and PS5_PORT (default port: 9021)" >&2
}

if [ "$#" -lt 1 ]; then
    usage
    exit 2
fi

ELF="$1"
HOST="${2:-${PS5_HOST:-}}"
PORT="${3:-${PS5_PORT:-9021}}"

if [ -z "$HOST" ]; then
    usage
    exit 2
fi
[ -f "$ELF" ] || { echo "error: $ELF does not exist" >&2; exit 2; }

port_open() {
    if command -v nc >/dev/null 2>&1; then
        nc -z -w 3 "$HOST" "$PORT" >/dev/null 2>&1
    elif command -v timeout >/dev/null 2>&1; then
        timeout 3 bash -c "exec 3<>/dev/tcp/$HOST/$PORT" >/dev/null 2>&1
    else
        bash -c "exec 3<>/dev/tcp/$HOST/$PORT" >/dev/null 2>&1
    fi
}

if ! port_open; then
    echo "error: cannot connect to $HOST:$PORT" >&2
    echo "Check that the loader is running and that this computer is on the same LAN." >&2
    echo "A remote or cloud machine cannot reach a 192.168.x.x address." >&2
    exit 1
fi

if command -v nc >/dev/null 2>&1; then
    nc -q0 "$HOST" "$PORT" < "$ELF"
elif command -v socat >/dev/null 2>&1; then
    socat - TCP:"$HOST":"$PORT" < "$ELF"
else
    echo "error: need nc or socat to upload" >&2
    exit 2
fi

echo "sent $ELF to $HOST:$PORT"
