# Kinexon LPS Position Generator & Pitch Viewer

[![CI](https://github.com/essiarab/kinexon/actions/workflows/ci.yml/badge.svg)](https://github.com/essiarab/kinexon/actions/workflows/ci.yml)

A high-performance C++20 real-time simulation, monitoring, and visualization suite for Local Positioning Systems (LPS) in professional sports analytics.

The platform provides an end-to-end LPS pipeline:
- **Simple Generator**: Zero-allocation single-threaded generator simulating a configurable number of athletes (default: 10) on a configurable field (default: 100x100m) with semi-implicit Euler integration, speed clamping, and elastic boundary reflection.
- **Subscriber**: Streamlined real-time telemetry auditor deriving instantaneous velocities ($v = \Delta d / \Delta t$) across multi-sensor streams.
- **Simple Viewer**: Lightweight OpenCV-based 2D visualizer with standard, FIFA, and NBA stadium presets, velocity heading chevrons, per-sensor color-coded markers, and fading motion breadcrumbs.

For detailed architectural specifications, mathematical models, and data contracts, see:
- 📄 **[`docs/DESIGN_SIMPLE.md`](docs/DESIGN_SIMPLE.md)** ([HTML Preview](docs/DESIGN_SIMPLE.html)): Baseline Generator, Telemetry Subscriber, and Simple Viewer design specifications.
- 📄 **[`lib/zmq/README.md`](lib/zmq/README.md)**: ZeroMQ transport library (`kinexon_zmq`), brokerless architecture, and RAII socket abstractions.
- 📄 **[`lib/util/README.md`](lib/util/README.md)**: RAII engine lifecycle coordinator and POSIX signal (`SIGINT`/`SIGTERM`) management.
- 🗺️ **[Future Roadmap & Out-of-Scope Capabilities](#future-roadmap--out-of-scope-features)**: Technical capabilities identified for future architectural phases.

---

## Visual Architecture & Pipeline

### Visual Output (30-Second Runs)

Standard 100x100m pitch (default):
<p align="center">
  <img src="docs/images/architecture_simple_30s.png" alt="Standard 100x100m pitch after a 30-second run" width="80%" />
</p>

FIFA regulation pitch (`--fifa`) and NBA court (`--nba`):
<p align="center">
  <img src="docs/images/stadium_fifa.png" alt="FIFA 105x68m pitch after a 30-second run" width="54%" />
  <img src="docs/images/stadium_nba.png" alt="NBA 28.65x15.24m court after a 30-second run" width="42%" />
</p>

*Speed labels are raw per-tick estimates computed from two consecutive noisy position fixes (±30 cm), so individual readings can exceed the generator's 8.5 m/s cap; see [Velocity Telemetry Smoothing](#future-roadmap--out-of-scope-features).*

### Pipeline Architecture Diagram
<p align="center">
  <img src="docs/images/simple_architecture_diagram.svg" alt="Simple Pipeline Architecture Diagram" width="100%" style="max-width:960px;" />
</p>

---

## Architecture Overview

```mermaid
flowchart TD
    GEN["<b>Simple Generator</b> (<code>simple</code>)<br/>• Single-threaded zero-allocation simulation<br/>• Semi-implicit Euler integration (x += v·dt)<br/>• Configurable field (default 100x100m)<br/>• Speed clamping [0, 8.5 m/s]<br/>• Elastic boundary reflection"]

    BUS(["<b>ZeroMQ PUB Bus</b> (<code>tcp://*:5556</code>)<br/>Protobuf Stream (<code>Position</code>)"])

    SUB["<b>Subscriber</b> (<code>subscriber</code>)<br/>• Real-time stream auditing<br/>• Instantaneous speed derivation (m/s)"]
    VIEW["<b>Simple Viewer</b> (<code>simple_viewer</code>)<br/>• 2D visualizer (standard / FIFA / NBA)<br/>• Pitch coordinate mapping<br/>• Per-sensor markers & heading chevrons<br/>• Fading motion breadcrumbs"]

    GEN -->|Publish Telemetry| BUS
    BUS -->|Subscribe| SUB
    BUS -->|Subscribe| VIEW
```

| Component | Target Binary / Module | Role & Responsibility | Key Characteristics |
| :--- | :--- | :--- | :--- |
| **Simple Generator** | `./build/simple` | Outfield player simulation & telemetry publisher | Single-threaded, zero-allocation loop, semi-implicit Euler integration, elastic boundary reflection |
| **Telemetry Bus** | [`lib/zmq`](lib/zmq/README.md) (`tcp://*:5556`) | Low-latency multicast telemetry distribution ([Technical Guide](lib/zmq/README.md)) | ZeroMQ PUB/SUB socket broadcasting serialized Protocol Buffers `Position` messages |
| **Subscriber** | `./build/subscriber` | Real-time console stream auditor | Instantaneous velocity derivation ($v = \Delta d / \Delta t$), low-overhead CLI monitoring |
| **Simple Viewer** | `./build/simple_viewer` | Minimalist 2D pitch visualizer | OpenCV canvas, stadium presets, pitch coordinate scaling, per-sensor color-coded markers, motion trails |

---

## How It Works

- **Motion model** ([`simple_player.h`](generator/simple/simple_player.h)): on every tick a random acceleration (up to ±3.5 m/s² per axis) updates each athlete's velocity, which then updates the position (semi-implicit Euler), so athletes move in smooth curves instead of jumping around. Speed is capped at 8.5 m/s by scaling the whole velocity vector, which keeps the running direction; clamping x and y separately would let diagonal runners reach 12 m/s. Athletes bounce off the field edges.
- **Measurement noise**: up to ±30 cm of random jitter is added only when a position is serialized, so the simulated state itself never drifts. Consumers derive speed from two consecutive noisy positions, so displayed speeds are noisy too (see the [roadmap](#future-roadmap--out-of-scope-features)).
- **Transport** ([`lib/zmq`](lib/zmq/README.md)): brokerless ZeroMQ PUB/SUB carrying one Protobuf `Position` message per athlete per tick. The publisher drops stale packets when a subscriber falls behind (`sndhwm = 1000`) and releases its port immediately on exit (`linger = 0`); the viewer drains its queue without blocking.

The full derivations and design rationale are in the [design document](docs/DESIGN_SIMPLE.md#33-kinematics-velocity-momentum--measurement-noise).

---

## Prerequisites

On Ubuntu / Debian (including WSL):

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libprotobuf-dev protobuf-compiler libzmq3-dev libopencv-dev
```
*(Note: `cppzmq` C++ headers are automatically resolved via CMake `FetchContent` if not pre-installed on the host system. GoogleTest is downloaded the same way when tests are enabled.)*

Optional developer tools: `python3` (CLI lifecycle tests), `xvfb` (headless GUI tests), `clang-format` and `clang-tidy` (formatting and static analysis), `gcovr` (coverage reports).

A C++20 compiler whose standard library provides `<format>` is required; CI and the reference setup use GCC 13.

---

## Build

Build all executables and unit test suites from the repository root:

```bash
cmake -B build -S .
cmake --build build -j$(nproc)
```

This compiles the following targets into `./build`:
- `simple` — Simple baseline generator executable
- `subscriber` — Stream auditing and speed tracking console client
- `simple_viewer` — 2D pitch visualizer executable (plus `viewer`, a copy under a shorter name)
- `simple_tests`, `subscriber_tests`, `simple_viewer_tests`, `zmq_tests`, `util_tests` — GoogleTest test runners
- `benchmark_simple` — Performance micro-benchmarks

CMake options (all `ON` by default unless noted):

| Option | Effect |
| :--- | :--- |
| `BUILD_VIEWER` | Build the OpenCV viewer and its tests (turn `OFF` to build without OpenCV) |
| `BUILD_TESTS` | Build unit and CLI tests (turn `OFF` to skip the GoogleTest download) |
| `BUILD_BENCHMARKS` | Build `benchmark_simple` |
| `ENABLE_SANITIZERS` | `OFF` by default; enables AddressSanitizer + UndefinedBehaviorSanitizer |
| `ENABLE_COVERAGE` | `OFF` by default; enables `gcov` instrumentation |

---

## Running the Application

### Option 1: All-in-One Runner Script (`run.sh` & `run.ps1`)

The project includes an all-in-one runner script that builds the project, launches the generator in the background with translated metric dimensions, starts the subscriber or GUI pitch viewer in the foreground, and traps `SIGINT`/`SIGTERM` for clean process teardown. If the generator cannot start (for example because another generator already owns the port), the script stops with an error instead of attaching the client to the stale publisher:

```bash
# Standard 100x100m square field (default):
./run.sh                              # Generator + Subscriber CLI
./run.sh --viewer                     # Generator + Simple Viewer (GUI)

# FIFA regulation soccer pitch (105x68m):
./run.sh --fifa --viewer              # Translates to --length 105 --width 68 for generator

# NBA regulation basketball court (28.65x15.24m):
./run.sh --nba --viewer               # Translates to --length 28.65 --width 15.24 for generator

# Custom metric field dimensions:
./run.sh --viewer -l 120 -w 80

# Optional explicit generator selector ("simple" is currently the only generator):
./run.sh simple --nba --viewer
```

Any other arguments are forwarded to the client (subscriber or viewer), e.g. `./run.sh --viewer --snapshot pitch.png --frames 30`.

On Windows, use the PowerShell runner `run.ps1`, which forwards to `run.sh` inside WSL (arguments are passed verbatim via `wsl --exec`):
```powershell
.\run.ps1 -Viewer                     # Standard 100x100m Pitch
.\run.ps1 -Fifa -Viewer               # FIFA 105x68m Pitch
.\run.ps1 -Nba -Viewer                # NBA 28.65x15.24m Court
```

### Option 2: Manual Execution & CLI Flags

All executables support standard command-line options and `--help` menus. Arguments are validated strictly: unknown options, missing values, and malformed or out-of-range numbers print an error and exit with code `1`, as do transport errors such as a port already in use or an unsupported endpoint.

#### Generator (`simple`):
The generator is **pitch/sport-agnostic** and accepts metric dimensions directly:
```bash
# View options
./build/simple --help

# Standard 100x100m pitch roaming at 10 Hz:
./build/simple

# FIFA regulation dimensions (105x68m) with 22 players at 20 Hz:
./build/simple --length 105 --width 68 --players 22 --rate 20

# NBA court dimensions (28.65x15.24m) with 10 players:
./build/simple --length 28.65 --width 15.24 --players 10
```
Accepted ranges: `--players` 1–10000, `--rate` 1–1000 Hz, `--length` / `--width` any positive number of meters. The default endpoint `tcp://*:5556` listens on all network interfaces; use `-e tcp://127.0.0.1:5556` to keep telemetry local to the machine.

#### Subscriber (`subscriber`):
```bash
./build/subscriber --help
./build/subscriber --endpoint tcp://localhost:5556
./build/subscriber tcp://localhost:5556          # positional endpoint (backwards compatible)
```

#### 2D Pitch Viewer (`simple_viewer`):
The viewer supports sport-specific stadium presets and adaptive pixel scaling:
```bash
# View options
./build/simple_viewer --help

# Built-in stadium presets:
./build/simple_viewer --standard                    # Standard 100x100m square field (8 px/m)
./build/simple_viewer --fifa                        # FIFA regulation soccer pitch (105x68m, 10 px/m)
./build/simple_viewer --nba                         # NBA regulation basketball court (28.65x15.24m, 28 px/m)

# Custom field; the stadium preset is derived from the dimensions (105x68 -> FIFA, else custom):
./build/simple_viewer --length 120 --width 80

# Custom endpoint:
./build/simple_viewer -e tcp://192.168.1.20:5556

# Headless snapshot rendering (useful for CI / tests):
./build/simple_viewer --fifa --snapshot /tmp/fifa.png --frames 15
./build/simple_viewer --nba --snapshot /tmp/nba.png --duration 3.0
```
Options are applied left to right, so a later preset or dimension overrides an earlier one (`--fifa --length 50` gives a custom 50x68m pitch). A snapshot that cannot be written (unsupported extension, missing directory) prints an error and exits with code `1`.

##### Interactive GUI Controls & Hotkeys:
When running in interactive GUI mode, the viewer provides real-time keyboard shortcuts:

| Key | Action | Description |
| :--- | :--- | :--- |
| <kbd>Space</kbd> | **Pause / Resume** | Halts/resumes telemetry ingestion; the status indicator in the top HUD switches from green `LIVE` to amber `PAUSED` |
| <kbd>C</kbd> / <kbd>c</kbd> | **Toggle Chevrons** | Toggles athlete velocity orientation heading chevrons on and off dynamically |
| <kbd>T</kbd> / <kbd>t</kbd> | **Toggle Trails** | Toggles fading motion breadcrumb trails on and off dynamically |
| <kbd>1</kbd> / <kbd>P</kbd> / <kbd>B</kbd> | **Standard Pitch** | Switches canvas and pitch geometry dynamically to Standard 100×100m (supports Numpad 1, AZERTY `&`) |
| <kbd>2</kbd> / <kbd>F</kbd> | **FIFA Pitch** | Switches canvas and pitch geometry dynamically to FIFA regulation (105×68m, supports Numpad 2, AZERTY `é`) |
| <kbd>3</kbd> / <kbd>N</kbd> | **NBA Court** | Switches canvas and court geometry dynamically to NBA regulation (28.65×15.24m, supports Numpad 3, AZERTY `"`) |
| <kbd>S</kbd> / <kbd>s</kbd> | **Interactive Snapshot** | Captures the current frame to disk (`snapshot_<timestamp>.png` or configured path) |
| <kbd>Q</kbd> / <kbd>Esc</kbd> | **Quit** | Exits the visualizer cleanly |

Keys are read with `cv::waitKeyEx`, so extended keys such as arrows and function keys are ignored rather than being mistaken for letter shortcuts, and held modifier keys (e.g. NumLock) do not interfere.

* **Velocity Orientation Chevrons**: Moving athletes ($v \ge 0.2\text{ m/s}$) are rendered with a high-contrast directional chevron pointing along their instantaneous heading $\theta = \text{atan2}(v_y, v_x)$ in screen space, providing instant visual feedback on athlete momentum and trajectory orientation. Can be toggled on/off at runtime via <kbd>C</kbd>.

---

## Stadiums

The generator is sport-agnostic: it only takes metric dimensions (`--length`, `--width`) and ignores sport flags. Stadium geometry and colors live entirely in the viewer (`viewer/simple/`), and `run.sh` / `run.ps1` translate a sport flag into dimensions for the generator while passing the flag to the viewer.

| Preset | Flag | Dimensions | Scale | Markings |
| :--- | :--- | :--- | :--- | :--- |
| **Standard Pitch** | `--standard` | 100 × 100 m | 8 px/m | Grass turf, perimeter, halfway line, center circle ($r = 9.15$ m), center spot |
| **FIFA Soccer Pitch** | `--fifa` | 105 × 68 m | 10 px/m | Mown stripes, penalty areas (16.5 × 40.32 m), goal areas (5.5 × 18.32 m), penalty spots and arcs, corner arcs, goal nets |
| **NBA Basketball Court** | `--nba` | 28.65 × 15.24 m (94 × 50 ft) | 28 px/m | Blue floor with crimson apron, keys, free-throw circles, 3-point arcs, restricted arcs, backboards and rims |

Each stadium's name, flag, dimensions, and scale are defined once, in the `StadiumPreset` table in [`simple_view_config.h`](viewer/simple/simple_view_config.h). To add one (e.g. tennis), follow the four steps in the [design guide](docs/DESIGN_SIMPLE.md#55-step-by-step-developer-guide-adding-a-new-stadium).

The screenshots at the top were produced by running the generator for 30 seconds with matching dimensions and a headless viewer snapshot, e.g. `./run.sh --fifa --viewer --snapshot stadium_fifa.png --duration 30`.

---

## Performance Micro-Benchmarks

The project includes high-resolution micro-benchmarks measuring nanosecond kinematic throughput and serialization efficiency:

```bash
./build/benchmark_simple
```

*Example results (Release build, GCC 13, x86_64 Linux under WSL2); absolute numbers vary by machine:*
* **Kinematic Step (`SimplePlayer::Step`)**: **~1.1 ns / op** (~920 million athlete updates / sec).
* **Protobuf Serialization (`SimplePlayer::ToProto`)**: **~19 ns / msg** (~52 million msgs / sec, ~1.2 GB/s).
* **Speed Derivation (`SensorState::Update`)**: **~2.8 ns / op** (~350 million updates / sec).

---

## Memory Safety & Runtime Sanitizers (ASan / UBSan)

To verify zero memory leaks, out-of-bounds accesses, and undefined behavior, configure CMake with `ENABLE_SANITIZERS=ON`:

```bash
cmake -B build_san -DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON
cmake --build build_san -j
ctest --test-dir build_san --output-on-failure --timeout 300
```

Known third-party GUI/font library leaks (Fontconfig, GLib, FreeType, X11) are suppressed via [`tools/lsan.supp`](tools/lsan.supp), which CMake applies to the test suites automatically.

---

## Code Quality: Formatting & Static Analysis

Both checks run in CI and must pass.

```bash
# Formatting (Google-based style from .clang-format, 100-column limit):
find generator subscriber viewer lib benchmark -name "*.h" -o -name "*.cpp" | xargs clang-format --dry-run --Werror

# Static analysis (config in .clang-tidy; needs compile_commands.json and generated protobuf headers):
cmake -B build -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build --target kinexon_proto
run-clang-tidy -quiet -p build '/(generator/simple|subscriber|viewer/simple)/main\.cpp$|/benchmark/'
```

The codebase is clean under the enabled `bugprone`, `performance`, `modernize`, and `readability` checks, and every finding is treated as an error. Suppress a genuine false positive in place with `// NOLINTNEXTLINE(<check-name>)` plus a short reason. Headers are analyzed through the entry points they are included from.

---

## Unit Testing & Coverage

Line coverage is measured with GCC 13 and `gcovr` over the generator, subscriber, viewer, and `lib/`, including their tests: **3,220 / 3,231 lines execute (99.7%)**. Every production source line is executed except two closing braces, of `SimpleViewerEngine::RenderFrame()` and `CreateCustomPlayers()`, which gcov attributes to compiler-generated exception-cleanup paths. The other nine unexecuted lines are defensive failure branches inside the tests themselves.

```bash
# Execute full CTest suite (21/21 tests pass):
ctest --test-dir build --output-on-failure --timeout 300

# Coverage build:
cmake -B build_cov -DCMAKE_BUILD_TYPE=Debug -DENABLE_COVERAGE=ON
cmake --build build_cov -j && ctest --test-dir build_cov --timeout 300

# Generate line coverage report:
gcovr --gcov-executable gcov-13 -r . --filter 'generator/' --filter 'viewer/' --filter 'subscriber/' --filter 'lib/' --txt
```

Individual test executables (148 GoogleTest cases in total):
- `./build/simple_tests` — 30 tests (generator kinematics, bounds, proto serialization, CLI parsing, lifecycle)
- `./build/subscriber_tests` — 18 tests (packet ingestion, velocity derivation, monotonicity guard)
- `./build/simple_viewer_tests` — 85 tests (CLI parsing, coordinate projections, stadium presets, chevrons, key decoding, snapshots, HUD, interactive lifecycle)
- `./build/zmq_tests` — 10 tests (PUB/SUB transports, framing, non-blocking polling, zero linger)
- `./build/util_tests` — 5 tests (scoped engine signal handlers, exception safety)

CTest also runs 15 command-line tests against the real binaries (`--help`, invalid and unknown arguments, missing values, bad endpoints, snapshot output) and `tools/test_cli_lifecycle.py`, which checks clean `SIGINT` shutdown and that a second generator on an already-bound port exits with a clear error.

> **Note:** interactive viewer tests must call `viewer.Run()` on the main thread. With the Qt HighGUI backend used by Ubuntu's OpenCV packages, window calls made from another thread block until the GUI thread handles them, so running the viewer on a worker thread while the main thread waits deadlocks. The `RunInteractiveWithController` helper in `simple_viewer_engine_test.cpp` shows the pattern.

---

## Docker

The generator ships as a small Alpine-based image (~8 MB) that runs as an unprivileged user:

```bash
docker build -f generator/simple/Dockerfile -t kinexon-simple .
docker run --rm -p 5556:5556 kinexon-simple --players 22 --length 105 --width 68
```

The image build also compiles and runs `SimpleTests`. The container stops cleanly on `docker stop` (the generator handles `SIGTERM`).

---

## Project Structure

```text
├── CMakeLists.txt              # Root build configuration (all targets and tests)
├── run.sh                      # Build and run orchestrator (generator + subscriber/viewer)
├── run.ps1                     # Windows wrapper forwarding to run.sh in WSL
├── .clang-format / .clang-tidy # Formatting and static-analysis rules (enforced in CI)
├── .github/workflows/ci.yml    # CI: formatting, clang-tidy, build & test, sanitizers, Docker
├── proto/
│   └── position.proto          # Protocol Buffers schema (Position)
├── generator/simple/           # Single-threaded LPS generator
│   ├── Dockerfile              # Alpine image, non-root runtime user
│   ├── main.cpp
│   ├── simple_engine.h         # Tick loop, publishing, lifecycle
│   ├── simple_generator_config.h  # CLI options and validation
│   ├── simple_player.h         # Athlete kinematics and noise
│   └── tests/                  # simple_engine / simple_generator_config / simple_player tests
├── subscriber/                 # Telemetry auditing subscriber
│   ├── main.cpp
│   ├── sensor_state.h          # Per-sensor speed derivation
│   ├── subscriber_engine.h
│   └── tests/                  # sensor_state / subscriber_engine tests
├── viewer/simple/              # 2D pitch visualizer
│   ├── main.cpp
│   ├── simple_viewer_engine.h  # Orchestration: ingestion, rendering, interactive/snapshot modes
│   ├── simple_view_config.h    # Geometry, presets, coordinate projection
│   ├── command_line_parser.h   # CLI parsing and validation
│   ├── track_manager.h / simple_sensor_track.h  # Per-sensor state, trails, palette
│   ├── input_controller.h      # Key code -> action decoding
│   ├── viewer_window.h         # HighGUI window management
│   ├── snapshot_runner.h       # Headless capture and image writing
│   ├── scene_renderer.h        # Composite frame rendering
│   ├── player_renderer.h / hud_renderer.h          # Athletes, chevrons, trails, HUD
│   ├── pitch_renderer.h        # IPitchRenderer interface and PitchPainter
│   ├── standard_pitch.h / fifa.h / nba.h           # Stadium renderers
│   ├── stadium_preset.h        # Stadium factory
│   └── tests/                  # One test file per component
├── lib/
│   ├── zmq/                    # ZeroMQ PUB/SUB transport library (README.md, tests/)
│   └── util/                   # ScopedEngineRun lifecycle and signal handling (README.md, tests/)
├── benchmark/
│   └── benchmark_simple.cpp    # Micro-benchmarks
├── tools/
│   ├── lsan.supp               # LeakSanitizer suppressions for third-party GUI libraries
│   ├── test_cli_lifecycle.py   # CLI lifecycle tests (run by CTest)
│   └── render_design_html.py   # Regenerates DESIGN_SIMPLE.html from the Markdown (needs pandoc)
└── docs/
    ├── DESIGN_SIMPLE.md        # Design specification (source of truth)
    ├── DESIGN_SIMPLE.html      # Generated from DESIGN_SIMPLE.md; do not edit by hand
    └── images/
```

---

## Future Roadmap & Out-of-Scope Features

The current release is a deterministic, single-threaded baseline. These capabilities are deliberately **out of scope** for now:

| Feature Area | Baseline Implementation | Out-of-Scope Future Enhancement |
| :--- | :--- | :--- |
| **Inter-Agent Collision Avoidance** | Independent particles; agents pass through each other | **Helbing Social Force Model**: Microscopic repulsive potential field (3.0 m comfort radius) ensuring tactical spacing and collision avoidance. |
| **Pitch Boundary Interaction** | Specular hard elastic bounce at the field perimeter lines | **Hookean Soft Margin Steering**: Progressive restorative potential well (8.0 m buffer) guiding athletes into smooth curvilinear turns away from sidelines. |
| **Role-Specific Spatial Manifolds** | Identical outfield roamers (default 10) across the full field | **Sticky Goalkeepers**: Hard confinement of goalkeepers (Home #1, Away #6) to regulation 18-yard penalty areas (16.5 m × 40.32 m). |
| **Vertical Kinematic Dynamics** | Fixed z = 1.50 m elevation (+ measurement jitter) | **Biomechanical Running Gait**: Harmonic spring-mass oscillation modeling 5 cm COM stride bounce. |
| **Execution Concurrency** | Single-threaded sequential tick and publish loop | **Multi-Threaded MPSC Architecture**: Persistent C++20 `ThreadPool` + lock-free `SpatialRegistry` (`alignas(64)`) + MPSC `BoundedQueue` ring buffer. |
| **Velocity Telemetry Smoothing** | Raw discrete finite-difference speed ($v = \Delta d / \Delta t$) | **Digital Low-Pass Filter**: Exponential Moving Average (EMA, alpha = 0.35) in visualizers/subscribers to suppress RF noise spikes. |
