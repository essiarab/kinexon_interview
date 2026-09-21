#!/usr/bin/env bash
# Copyright 2026 Kinexon Platform. All rights reserved.
#
# run.sh - All-in-one build, launch, and orchestration runner script.
#
# Usage:
#   ./run.sh                  # Runs Simple Generator + Subscriber
#   ./run.sh --viewer         # Runs Simple Generator + Simple Viewer
#

set -e

# Change directory to the workspace project root
cd "$(dirname "$0")"

# 1. Compile and build all project targets using available CPU cores
echo "==> Building project..."
cmake -B build -S .
cmake --build build -j$(nproc)

# 2. Check for --viewer flag
USE_VIEWER=0
for arg in "$@"; do
    if [ "$arg" = "--viewer" ]; then
        USE_VIEWER=1
    fi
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

# 4. Launch generator in the background
echo "==> Starting Generator -> $GEN_BIN"
"$GEN_BIN" &
GEN_PID=$!

# Brief pause to allow ZeroMQ to bind the socket endpoint
sleep 0.5

# 5. Launch client in the foreground (Ctrl+C exits both processes cleanly)
echo "==> Starting $CLIENT_NAME -> $CLIENT_BIN (Press Ctrl+C or 'q' to stop)"
"$CLIENT_BIN"
