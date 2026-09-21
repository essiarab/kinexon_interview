#!/usr/bin/env python3
# Copyright 2026 Kinexon Simulation Platform. All rights reserved.
#
# Automated lifecycle tests for CLI binary executables (simple, subscriber).

import os
import signal
import subprocess
import sys
import time

def main():
    build_dir = sys.argv[1] if len(sys.argv) > 1 else "."

    simple_bin = os.path.join(build_dir, "simple")
    sub_bin = os.path.join(build_dir, "subscriber")

    # 1. Simple generator lifecycle with clean SIGINT stop
    p1 = subprocess.Popen([simple_bin, "-e", "ipc:///tmp/cov_cli_simple.ipc"])
    time.sleep(0.15)
    p1.send_signal(signal.SIGINT)
    ret1 = p1.wait(timeout=3)
    if ret1 != 0:
        sys.exit(f"Error: simple exited with {ret1}")

    # 2. Subscriber lifecycle with -e flag and clean SIGINT stop
    p2 = subprocess.Popen([sub_bin, "-e", "ipc:///tmp/cov_cli_sub.ipc"])
    time.sleep(0.15)
    p2.send_signal(signal.SIGINT)
    ret2 = p2.wait(timeout=3)
    if ret2 != 0:
        sys.exit(f"Error: subscriber -e exited with {ret2}")

    # 3. Subscriber lifecycle with positional endpoint argument
    p3 = subprocess.Popen([sub_bin, "ipc:///tmp/cov_cli_sub_pos.ipc"])
    time.sleep(0.15)
    p3.send_signal(signal.SIGINT)
    ret3 = p3.wait(timeout=3)
    if ret3 != 0:
        sys.exit(f"Error: subscriber positional exited with {ret3}")

    print("All CLI lifecycle tests passed cleanly.")

if __name__ == "__main__":
    main()
