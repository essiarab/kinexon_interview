# Kinexon LPS Position Generator & Pitch Viewer

[![CI](https://github.com/essiarab/kinexon/actions/workflows/ci.yml/badge.svg)](https://github.com/essiarab/kinexon/actions/workflows/ci.yml)

A high-performance C++20 real-time simulation, monitoring, and visualization suite for Local Positioning Systems (LPS) in professional sports analytics.

The platform provides an end-to-end LPS pipeline:
- **Simple Generator**: Zero-allocation single-threaded generator producing 10 outfield agents roaming a standard 100x100m pitch with semi-implicit Euler integration, speed clamping, and elastic boundary reflection.
- **Subscriber**: Streamlined real-time telemetry auditor deriving instantaneous velocities ($v = \Delta d / \Delta t$) across multi-sensor streams.
- **Simple Viewer**: Lightweight, minimalist OpenCV-based 2D pitch visualizer rendering 100x100m pitch coordinates, dynamic velocity vectors, color-coded team markers, and fading motion breadcrumbs.

For detailed architectural specifications, mathematical models, and data contracts, see:
- 📄 **[`docs/DESIGN_SIMPLE.md`](docs/DESIGN_SIMPLE.md)** ([HTML Preview](docs/DESIGN_SIMPLE.html)): Baseline Generator, Telemetry Subscriber, and Simple Viewer design specifications.

---

## Visual Architecture & Pipeline

### Steady-State Visual Output (100x100m Pitch)
<p align="center">
  <img src="docs/images/architecture_simple_30s.png" alt="Simple Generator 30s Steady-State" width="80%" />
</p>

### Pipeline Architecture Diagram
<p align="center">
  <img src="docs/images/simple_architecture_diagram.svg" alt="Simple Pipeline Architecture Diagram" width="100%" style="max-width:960px;" />
</p>

---

## Architecture Overview

```mermaid
flowchart TD
    GEN["<b>Simple Generator</b> (<code>simple</code>)<br/>• Single-threaded zero-allocation simulation<br/>• Semi-implicit Euler integration (x += v·dt)<br/>• Standard 100x100m pitch roaming<br/>• Speed clamping [0, 8.0 m/s]<br/>• Elastic boundary reflection with restitution"]

    BUS(["<b>ZeroMQ PUB Bus</b> (<code>tcp://*:5556</code>)<br/>Protobuf Stream (<code>Position</code>)"])

    SUB["<b>Subscriber</b> (<code>subscriber</code>)<br/>• Real-time stream auditing<br/>• Instantaneous speed derivation (m/s)"]
    VIEW["<b>Simple Viewer</b> (<code>simple_viewer</code>)<br/>• Minimalist 2D pitch visualizer<br/>• Pitch coordinate mapping<br/>• Team marker rendering<br/>• Fading motion breadcrumbs"]

    GEN -->|Publish Telemetry| BUS
    BUS -->|Subscribe| SUB
    BUS -->|Subscribe| VIEW
```

| Component | Target Binary | Role & Responsibility | Key Characteristics |
| :--- | :--- | :--- | :--- |
| **Simple Generator** | `./build/simple` | Outfield player simulation & telemetry publisher | Single-threaded, zero-allocation loop, semi-implicit Euler integration, elastic boundary reflection |
| **Telemetry Bus** | `tcp://*:5556` | Low-latency multicast telemetry distribution | ZeroMQ PUB/SUB socket broadcasting serialized Protocol Buffers `Position` messages |
| **Subscriber** | `./build/subscriber` | Real-time console stream auditor | Instantaneous velocity derivation ($v = \Delta d / \Delta t$), low-overhead CLI monitoring |
| **Simple Viewer** | `./build/simple_viewer` | Minimalist 2D pitch visualizer | OpenCV canvas, pitch coordinate scaling, color-coded team markers, motion trails |

---

## Prerequisites

On Ubuntu / Debian (including WSL):

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libprotobuf-dev protobuf-compiler libzmq3-dev libopencv-dev
```
*(Note: `cppzmq` C++ headers are automatically resolved via CMake `FetchContent` if not pre-installed on the host system).*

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
- `simple_viewer` — Minimalist 100x100m pitch visualizer executable
- `SimpleTests`, `SubscriberTests`, `SimpleViewerTests`, `ZmqTests`, `UtilTests` — GoogleTest test runners

---

## Running the Application

### Option 1: All-in-One Runner Script (`run.sh`)

The project includes an all-in-one runner script that builds the project, launches the generator in the background, starts the subscriber or GUI pitch viewer in the foreground, and traps `SIGINT`/`SIGTERM` for clean process teardown:

```bash
# Run Simple Generator + Subscriber (default):
./run.sh

# Run Simple Generator + Simple Viewer (GUI):
./run.sh --viewer
```

### Option 2: Manual Execution

In terminal 1 (Generator):
```bash
./build/simple
```

In terminal 2 (Subscriber or Viewer):
```bash
# Option A: Terminal subscriber
./build/subscriber

# Option B: Graphical viewer
./build/simple_viewer
```

---

## Unit Testing & Verification

The test suites achieve comprehensive test coverage across all components:

```bash
cd build
ctest --output-on-failure
```

Or run test binaries individually:
- `./build/generator/simple/tests/SimpleTests`
- `./build/subscriber/tests/SubscriberTests`
- `./build/viewer/simple/tests/SimpleViewerTests`
- `./build/lib/zmq/tests/ZmqTests`
- `./build/lib/util/tests/UtilTests`

---

## Project Structure

```text
├── CMakeLists.txt              # Root build configuration
├── run.sh                      # Build and execution orchestrator
├── README.md                   # Platform documentation
├── proto/
│   └── position.proto          # Protocol Buffers schema (Position)
├── generator/
│   └── simple/                 # Single-threaded LPS generator
│       ├── CMakeLists.txt
│       ├── Dockerfile
│       ├── main.cpp
│       ├── simple_engine.h
│       ├── simple_player.h
│       └── tests/
│           ├── CMakeLists.txt
│           └── simple_test.cpp
├── subscriber/                 # Telemetry auditing subscriber
│   ├── CMakeLists.txt
│   ├── main.cpp
│   ├── sensor_state.h
│   ├── subscriber_engine.h
│   └── tests/
│       ├── CMakeLists.txt
│       └── subscriber_test.cpp
├── viewer/
│   └── simple/                 # 2D pitch visualizer
│       ├── CMakeLists.txt
│       ├── main.cpp
│       ├── simple_pitch_renderer.h
│       ├── simple_sensor_track.h
│       ├── simple_view_config.h
│       ├── simple_viewer_engine.h
│       └── tests/
│           ├── CMakeLists.txt
│           └── simple_viewer_test.cpp
├── lib/                        # Core shared modular libraries
│   ├── zmq/                    # ZeroMQ pub/sub wrappers
│   │   ├── CMakeLists.txt
│   │   ├── zmq_publisher.h
│   │   ├── zmq_subscriber.h
│   │   └── tests/
│   │       ├── CMakeLists.txt
│   │       └── zmq_test.cpp
│   └── util/                   # Scoped engine runner utility
│       ├── CMakeLists.txt
│       ├── scoped_engine_run.h
│       └── tests/
│           ├── CMakeLists.txt
│           └── util_test.cpp
└── docs/                       # Architecture diagrams & specifications
    ├── DESIGN_SIMPLE.md
    ├── DESIGN_SIMPLE.html
    └── images/
        ├── architecture_simple_30s.png
        └── simple_architecture_diagram.svg
```
