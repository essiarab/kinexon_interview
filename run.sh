#!/usr/bin/env bash
# Copyright 2026 Kinexon Platform. All rights reserved.
#
# run.sh - All-in-one build, launch, and orchestration runner script.
#
# Usage:
#   ./run.sh                  # Runs Simple Generator + Subscriber (100x100m)
#   ./run.sh --viewer         # Runs Simple Generator + Simple Viewer (100x100m)
#   ./run.sh --fifa --viewer  # Runs Generator (105x68m) + Simple Viewer (FIFA pitch)
#   ./run.sh --nba --viewer   # Runs Generator (28.65x15.24m) + Simple Viewer (NBA court)
#   ./run.sh simple --viewer  # Explicitly selects the simple generator (the default)
#

set -e

# Change directory to the workspace project root
cd "$(dirname "$0")"

# 1. Compile and build all project targets using available CPU cores
echo "==> Building project..."
cmake -B build -S .
cmake --build build -j$(nproc)

# 2. Parse command-line flags and translate stadium presets
USE_VIEWER=0
FIELD_LEN=100
FIELD_WID=100
STADIUM_FLAG=""
EXTRA_ARGS=()

while [ $# -gt 0 ]; do
    case "$1" in
        simple)
            # Generator variant selector; "simple" is currently the only generator.
            shift
            ;;
        --viewer|-v)
            USE_VIEWER=1
            shift
            ;;
        --fifa|--fifa-regulation|--fifa_regulation)
            FIELD_LEN=105
            FIELD_WID=68
            STADIUM_FLAG="--fifa"
            shift
            ;;
        --nba|--nba-court|--nba_court|--basketball)
            FIELD_LEN=28.65
            FIELD_WID=15.24
            STADIUM_FLAG="--nba"
            shift
            ;;
        --standard)
            FIELD_LEN=100
            FIELD_WID=100
            STADIUM_FLAG="--standard"
            shift
            ;;
        -l|--length|--field-length|--field_length)
            FIELD_LEN="$2"
            shift 2
            ;;
        -w|--width|--field-width|--field_width)
            FIELD_WID="$2"
            shift 2
            ;;
        *)
            EXTRA_ARGS+=("$1")
            shift
            ;;
    esac
done

GEN_BIN="./build/simple"
if [ "$USE_VIEWER" -eq 1 ]; then
    CLIENT_BIN="./build/simple_viewer"
    CLIENT_NAME="Simple Viewer (OpenCV GUI)"
else
    CLIENT_BIN="./build/subscriber"
    CLIENT_NAME="Subscriber (Console CLI)"
fi

# Locate binaries if output paths differ
if [ ! -f "$CLIENT_BIN" ]; then
    CLIENT_BIN=$(find ./build -name "$(basename "$CLIENT_BIN")" -type f -executable | head -n 1)
fi
if [ ! -f "$GEN_BIN" ]; then
    GEN_BIN=$(find ./build -name "$(basename "$GEN_BIN")" -type f -executable | head -n 1)
fi

if [ -z "$GEN_BIN" ] || [ ! -f "$GEN_BIN" ] || [ -z "$CLIENT_BIN" ] || [ ! -f "$CLIENT_BIN" ]; then
    echo "Error: Executable binaries could not be located. Please verify your build targets."
    exit 1
fi

# 3. Safe signal traps guaranteeing background processes terminate cleanly
cleanup() {
    echo -e "\n==> Cleaning up background processes..."
    if [ -n "$GEN_PID" ] && kill -0 "$GEN_PID" 2>/dev/null; then
        kill "$GEN_PID" 2>/dev/null
        wait "$GEN_PID" 2>/dev/null
    fi
    echo "==> Cleanup complete."
}
trap cleanup EXIT INT TERM

# 4. Launch generator in the background (passed strictly field dimensions)
echo "==> Starting Generator -> $GEN_BIN --length $FIELD_LEN --width $FIELD_WID"
"$GEN_BIN" --length "$FIELD_LEN" --width "$FIELD_WID" &
GEN_PID=$!

# Brief pause to allow ZeroMQ to bind the socket endpoint
sleep 0.5

# Fail fast if the generator could not start (e.g. port already in use by another instance);
# otherwise the client would silently attach to whichever publisher already owns the port.
if ! kill -0 "$GEN_PID" 2>/dev/null; then
    wait "$GEN_PID" || true
    echo "Error: Generator failed to start (is another generator already running on the port?)."
    exit 1
fi

# 5. Launch client in the foreground (Ctrl+C exits both processes cleanly)
CLIENT_ARGS=()
if [ "$USE_VIEWER" -eq 1 ]; then
    if [ -n "$STADIUM_FLAG" ]; then
        CLIENT_ARGS+=("$STADIUM_FLAG")
    fi
fi
if [ ${#EXTRA_ARGS[@]} -gt 0 ]; then
    CLIENT_ARGS+=("${EXTRA_ARGS[@]}")
fi

echo "==> Starting $CLIENT_NAME -> $CLIENT_BIN ${CLIENT_ARGS[*]} (Press Ctrl+C or 'q' to stop)"
"$CLIENT_BIN" "${CLIENT_ARGS[@]}"
