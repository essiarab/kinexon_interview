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

## Kinematics, Motion Model & Noise Simulation

The Simple Generator simulates realistic athlete movement and radio-frequency tracking noise using a multi-stage kinematic pipeline implemented in [`generator/simple/simple_player.h`](generator/simple/simple_player.h):

### 1. The 2-Step Motion Update Chain ($a \to v \to x$)
Rather than picking random coordinates out of thin air (which would cause erratic teleportation), athletes follow a **semi-implicit Euler kinematic integration**:

$$\text{Random Acceleration } (a_x, a_y) \implies \text{Velocity Update } (v_x, v_y) \implies \text{Position Update } (x, y)$$

* **Step 1: Random Acceleration Impulse**:
  On each 10 Hz tick ($\Delta t = 0.1\text{ s}$), stochastic acceleration is drawn from a uniform distribution:
  ```cpp
  std::uniform_real_distribution<float> d_acc(-kMaxAcceleration, kMaxAcceleration);
  vx_ += d_acc(rng) * dt;
  vy_ += d_acc(rng) * dt;
  ```
  Where `kMaxAcceleration = 3.5f` ($\text{m/s}^2$). Accelerations are transient perturbations that modify velocity.
* **Step 2: Velocity Persistence & Momentum**:
  The `SimplePlayer` entity stores velocity (`vx_`, `vy_`) across ticks. If acceleration on a subsequent tick is zero, the athlete **coasts forward** naturally at their current speed, generating smooth human trajectory curvature rather than jagged motion.
* **Step 3: Position Integration**:
  The position is advanced along the updated velocity vector:
  ```cpp
  x_ = std::clamp(x_ + vx_ * dt, 0.0f, kFieldMax);
  y_ = std::clamp(y_ + vy_ * dt, 0.0f, kFieldMax);
  ```

### 2. Scalar Speed Derivation & Clamping (`std::hypot`)
To enforce biological human sprinting limits, scalar speed is evaluated using the Euclidean norm:

$$\text{Speed} = \|\vec{v}\|_2 = \sqrt{v_x^2 + v_y^2}$$

In C++, [`std::hypot(vx_, vy_)`](generator/simple/simple_player.h) calculates $\sqrt{v_x^2 + v_y^2}$ safely without intermediate floating-point overflow or underflow:

```cpp
const float speed = std::hypot(vx_, vy_);
if (speed > kMaxVelocity) {
  const float scale = kMaxVelocity / speed;
  vx_ *= scale;
  vy_ *= scale;
}
```

* **Sprint Cap**: `kMaxVelocity = 8.5f` ($8.5\text{ m/s} \approx 30.6\text{ km/h}$).
* **Concrete Scaling Example**:
  If random impulses accelerate an athlete to $v_x = 8.0\text{ m/s}$ and $v_y = 6.0\text{ m/s}$:
  $$\text{speed} = \sqrt{8.0^2 + 6.0^2} = \sqrt{64.0 + 36.0} = 10.0\text{ m/s}$$
  Since $10.0 > 8.5\text{ m/s}$, the velocity components are scaled by $\frac{8.5}{10.0} = 0.85$:
  $$v_x' = 8.0 \times 0.85 = \mathbf{6.8\text{ m/s}}, \quad v_y' = 6.0 \times 0.85 = \mathbf{5.1\text{ m/s}}$$
  $$\text{speed}' = \sqrt{6.8^2 + 5.1^2} = \sqrt{46.24 + 26.01} = \sqrt{72.25} = \mathbf{8.5\text{ m/s}}$$
  The player's exact movement heading direction is perfectly preserved while magnitude is clamped.

### 3. Elastic Boundary Reflection
When an athlete reaches the pitch perimeter ($100.0 \times 100.0\text{ m}$), an elastic collision inverts the normal velocity component:

```cpp
if (x_ <= 0.0f || x_ >= kFieldMax) vx_ = (x_ <= 0.0f ? std::abs(vx_) : -std::abs(vx_));
if (y_ <= 0.0f || y_ >= kFieldMax) vy_ = (y_ <= 0.0f ? std::abs(vy_) : -std::abs(vy_));
```

This reflects the athlete back into the playable pitch area, maintaining continuous roaming.

### 4. Telemetry Measurement Noise Jitter (LPS Sensor Error)
To simulate ultra-wideband (UWB) radio-frequency positioning noise, stochastic jitter is injected strictly during Protocol Buffers serialization in [`SimplePlayer::ToProto`](generator/simple/simple_player.h):

```cpp
void ToProto(Position& out, uint64_t ts_ms, std::mt19937& rng) const {
  std::uniform_real_distribution<float> d_noise(-kNoiseMagnitudeM, kNoiseMagnitudeM);
  out.set_sensorid(id_);
  out.set_timestamp_ms(ts_ms);

  auto* pos = out.mutable_position_m();
  pos->set_x_m(std::clamp(x_ + d_noise(rng), 0.0f, kFieldMax));
  pos->set_y_m(std::clamp(y_ + d_noise(rng), 0.0f, kFieldMax));
  pos->set_z_m(std::max(0.0f, z_ + d_noise(rng)));
}
```

* **Noise Magnitude**: `kNoiseMagnitudeM = 0.30f` ($\pm 30\text{ cm}$ spatial jitter envelope).
* **Boundary Safe**: `std::clamp(x_ + d_noise(rng), 0.0f, kFieldMax)` ensures simulated noise near the sidelines never projects coordinates outside the pitch boundary lines.
* **Separation of Concerns**: Because `ToProto(...)` is a `const` member function, the player's internal physical state (`x_`, `y_`, `z_`) remains pristine and uncorrupted. Measurement noise exists only on the network wire, preventing numerical error from accumulating over time.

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
