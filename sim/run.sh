#!/usr/bin/env bash
# Build and start the eegoread host simulator, then open it in the browser.
#   sim/run.sh [--port 8765] [--sd path/to/sdcard] [--no-open]
set -euo pipefail
DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
PORT=8765
OPEN=1
ARGS=(--port "$PORT")
while [ $# -gt 0 ]; do
  case "$1" in
    --port) PORT="${2:?--port requires a number}"; ARGS+=(--port "$PORT"); shift 2 ;;
    --sd) ARGS+=(--sd "${2:?--sd requires a directory}"); shift 2 ;;
    --no-open) OPEN=0; shift ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
done
cmake -S "$DIR" -B "$DIR/build" -G Ninja
cmake --build "$DIR/build" --target crosspoint-sim
mkdir -p "$DIR/sdcard"
[ "$OPEN" = 1 ] && (sleep 1 && open "http://localhost:$PORT") &
exec "$DIR/build/crosspoint-sim" "${ARGS[@]}"
