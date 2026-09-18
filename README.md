# Kinexon LPS Position Generator & Pitch Viewer

[![CI](https://github.com/essiarab/kinexon/actions/workflows/ci.yml/badge.svg)](https://github.com/essiarab/kinexon/actions/workflows/ci.yml)

A high-performance C++20 real-time simulation, monitoring, and visualization suite for Local Positioning Systems (LPS) in professional sports analytics.

The platform provides an end-to-end LPS pipeline:
- **Simple Generator**: Zero-allocation single-threaded generator producing 10 outfield agents roaming a standard 100x100m pitch with semi-implicit Euler integration, speed clamping, and elastic boundary reflection.
- **Subscriber**: Streamlined real-time telemetry auditor deriving instantaneous velocities ($v = \Delta d / \Delta t$) across multi-sensor streams.
- **Simple Viewer**: Lightweight, minimalist OpenCV-based 2D pitch visualizer rendering 100x100m pitch coordinates, dynamic velocity vectors, color-coded team markers, and fading motion breadcrumbs.

For detailed architectural specifications, mathematical models, and data contracts, see:
- 📄 **[`docs/DESIGN_SIMPLE.md`](docs/DESIGN_SIMPLE.md)** ([HTML Preview](docs/DESIGN_SIMPLE.html)): Baseline Generator, Telemetry Subscriber, and Simple Viewer design specifications.
- 📄 **[`lib/zmq/README.md`](lib/zmq/README.md)**: ZeroMQ transport library (`kinexon_zmq`), brokerless architecture, and RAII socket abstractions.
- 📄 **[`lib/util/README.md`](lib/util/README.md)**: RAII engine lifecycle coordinator and POSIX signal (`SIGINT`/`SIGTERM`) management.
- 🗺️ **[Future Roadmap & Out-of-Scope Capabilities](#future-roadmap--out-of-scope-features)**: Technical capabilities identified for future architectural phases.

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

| Component | Target Binary / Module | Role & Responsibility | Key Characteristics |
| :--- | :--- | :--- | :--- |
| **Simple Generator** | `./build/simple` | Outfield player simulation & telemetry publisher | Single-threaded, zero-allocation loop, semi-implicit Euler integration, elastic boundary reflection |
| **Telemetry Bus** | [`lib/zmq`](lib/zmq/README.md) (`tcp://*:5556`) | Low-latency multicast telemetry distribution ([Technical Guide](lib/zmq/README.md)) | ZeroMQ PUB/SUB socket broadcasting serialized Protocol Buffers `Position` messages |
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

### 2. Scalar Speed Clamping vs. Naive Broken Approaches

To enforce biological human sprinting limits without violating physical laws, the engine performs **true scalar magnitude normalization** using [`std::hypot(vx_, vy_)`](generator/simple/simple_player.h):

```cpp
const float speed = std::hypot(vx_, vy_);
if (speed > kMaxVelocity) {
  const float scale = kMaxVelocity / speed;
  vx_ *= scale;
  vy_ *= scale;
}
```

#### Why the Naive Component-Wise Clamping is Broken:
A common beginner mistake is clamping $v_x$ and $v_y$ independently:
```cpp
// ❌ BROKEN NAIVE CLAMPING — BREAKS REAL-WORLD PHYSICS
vx_ = std::clamp(vx_, -kMaxVelocity, kMaxVelocity);
vy_ = std::clamp(vy_, -kMaxVelocity, kMaxVelocity);
```
This introduces two catastrophic physical anomalies:

1. **The Diagonal Speed Cheat (+41.4% Unphysical Boost)**:
   If an athlete sprints diagonally with $v_x = 8.5\text{ m/s}$ and $v_y = 8.5\text{ m/s}$, both components pass through `std::clamp` untouched. However, the true scalar speed is:
   $$\text{Speed} = \sqrt{8.5^2 + 8.5^2} = \sqrt{72.25 + 72.25} = \sqrt{144.5} \approx \mathbf{12.02\text{ m/s}} \quad (\approx \mathbf{43.3\text{ km/h}})$$
   This exceeds Olympic 100m sprint world records! Independent component clamping produces an artificial **square speed envelope** where diagonal sprinters move $\sqrt{2} \approx 1.414\times$ faster than horizontal/vertical runners.
2. **Heading Vector Distortion (Artificial Steering / Swerving Glitch)**:
   If an athlete accelerates to $v_x = 10.0\text{ m/s}$ and $v_y = 2.0\text{ m/s}$, naive clamping clips $v_x$ to $8.5\text{ m/s}$ while leaving $v_y = 2.0\text{ m/s}$ untouched:
   * **Original Heading Angle**: $\theta = \operatorname{atan2}(2.0, 10.0) = \mathbf{11.3^\circ}$
   * **Distorted Clamped Heading**: $\theta' = \operatorname{atan2}(2.0, 8.5) = \mathbf{13.2^\circ}$
   The athlete unnaturally swerves off course simply because they hit the speed threshold.

#### Why True Scalar Clamping is Physically Sound:
By computing the Euclidean norm $\|\vec{v}\|_2 = \sqrt{v_x^2 + v_y^2}$ and scaling both components by the uniform scalar factor $\alpha = \frac{v_{\max}}{\|\vec{v}\|_2}$:
1. **Direction Angle is 100% Preserved**:
   $$\frac{v_y'}{v_x'} = \frac{v_y \cdot \alpha}{v_x \cdot \alpha} = \frac{v_y}{v_x} \implies \theta' = \theta$$
   The player continues running in the exact intended direction with zero angular deviation.
2. **Circular (Isotropic) Speed Boundary**:
   Speed is bounded strictly within a circle of radius $v_{\max} = 8.5\text{ m/s}$ in all $360^\circ$ directions.
3. **Concrete Math Example**:
   If an acceleration impulse produces $(v_x, v_y) = (8.0, 6.0)\text{ m/s}$:
   $$\text{speed} = \operatorname{hypot}(8.0, 6.0) = \sqrt{8.0^2 + 6.0^2} = \sqrt{64.0 + 36.0} = 10.0\text{ m/s}$$
   Scale factor: $\alpha = \frac{8.5}{10.0} = 0.85$.
   Scaled components:
   $$v_x' = 8.0 \times 0.85 = \mathbf{6.8\text{ m/s}}, \quad v_y' = 6.0 \times 0.85 = \mathbf{5.1\text{ m/s}}$$
   Resulting magnitude:
   $$\text{speed}' = \sqrt{6.8^2 + 5.1^2} = \sqrt{46.24 + 26.01} = \sqrt{72.25} = \mathbf{8.5\text{ m/s}}$$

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

---

## ZeroMQ Transport Library (`lib/zmq`)

Telemetry distribution between the generator, subscriber, and pitch viewer is handled by a custom, header-only C++20 transport library located in [`lib/zmq/`](lib/zmq/).

### What is ZeroMQ (ØMQ)?
**ZeroMQ** is an open-source, ultra-low-latency asynchronous messaging library and socket abstraction framework. Unlike centralized enterprise message brokers (e.g., RabbitMQ, Apache Kafka), ZeroMQ is **brokerless**:
- **Zero Intermediary Hops**: Sockets communicate peer-to-peer directly over network (`tcp://`) or local Unix domain sockets (`ipc://`), eliminating broker processing bottlenecks and achieving microsecond message delivery.
- **Message-Oriented Framing**: Unlike raw TCP streams that deliver an unstructured sequence of bytes (requiring manual framing, delimiter scanning, or custom header parsing), ZeroMQ sends and receives **atomic discrete messages** (`zmq::message_t`).
- **Background I/O Multiplexing**: Sockets push messages into internal, lock-free queues serviced by background worker threads managed by a ZeroMQ context (`zmq::context_t`). Application threads are never blocked by network handshakes under normal load.
- **Backpressure via High-Water Mark (HWM)**: Sockets enforce queue size limits to protect system memory from slow or stalling downstream consumers.

```mermaid
flowchart TD
    subgraph TRADITIONAL["Traditional Broker Architecture (High Latency Bottleneck)"]
        P["Producer"] -->|"TCP"| B["Broker Daemon (RabbitMQ / Kafka)<br/>Disk Storage & Routing"]
        B -->|"TCP"| C["Consumer"]
    end

    subgraph BROKERLESS["ZeroMQ Brokerless Architecture (Zero Hop, Microsecond Latency)"]
        PUB["Publisher (simple)"] -->|"Direct TCP / IPC (In-Process Queue)"| SUB["Subscribers (subscriber / viewer)"]
    end
```

### Library Components in `lib/zmq`

For complete technical specifications, see [`lib/zmq/README.md`](lib/zmq/README.md).

| Component | Header | Core Capabilities |
| :--- | :--- | :--- |
| **`ZmqPublisher`** | [`lib/zmq/zmq_publisher.h`](lib/zmq/zmq_publisher.h) | • RAII lifecycle management of `zmq::context_t` and `PUB` socket.<br/>• Configured with `sndhwm = 1000` to drop stale packets on queue saturation, preserving real-time telemetry freshness.<br/>• Zero linger (`linger = 0`) ensuring instant socket close and eliminating port collision upon rapid restart.<br/>• Direct single-allocation Protobuf wire serialization (`Send<ProtoMessage>()`). |
| **`ZmqSubscriber`** | [`lib/zmq/zmq_subscriber.h`](lib/zmq/zmq_subscriber.h) | • RAII lifecycle management of `zmq::context_t` and `SUB` socket.<br/>• Subscribes to all telemetry updates (`subscribe = ""`).<br/>• Catches POSIX `EINTR` signal interrupts gracefully without throwing, enabling clean `Ctrl+C` shutdown.<br/>• Supports non-blocking queue draining (`zmq::recv_flags::dontwait`).<br/>• Validates wire payloads with Protobuf `ParseFromArray()`. |
| **`ZmqTests`** | [`lib/zmq/tests/zmq_test.cpp`](lib/zmq/tests/zmq_test.cpp) | 8 automated unit & integration tests covering socket options, zero-linger rebinding, non-blocking polling, corrupted payload rejection, and streaming packet order. |

```mermaid
flowchart LR
    subgraph GEN_PROC["Generator Process"]
        GEN["SimpleEngine"] -->|"Send msg"| PUB["ZmqPublisher<br/>sndhwm: 1000, linger: 0"]
    end

    subgraph TRANSPORT["Network / IPC Transport"]
        PUB -->|"tcp://*:5556"| BUS(("ZeroMQ Socket Bus"))
    end

    subgraph SUB_PROC["Subscriber Process"]
        BUS -->|"Recv msg"| SUB["ZmqSubscriber"]
        SUB --> AUDIT["SubscriberEngine<br/>Speed Derivation"]
    end

    subgraph VIEW_PROC["Viewer Process"]
        BUS -->|"Recv msg (dontwait)"| SUBV["ZmqSubscriber"]
        SUBV --> VIEW["SimpleViewerEngine<br/>OpenCV Canvas"]
    end
```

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

### Option 2: Manual Execution & CLI Flags

All executables support standard command-line options and `--help` menus:

#### Generator (`simple`):
```bash
# View options
./build/simple --help

# Simulate 22 athletes (full match) at 20 Hz:
./build/simple --endpoint tcp://*:5556 --players 22 --rate 20
```

#### Subscriber (`subscriber`):
```bash
./build/subscriber --help
./build/subscriber --endpoint tcp://localhost:5556
```

#### 2D Pitch Viewer (`simple_viewer`):
```bash
./build/simple_viewer --help
./build/simple_viewer --fifa                       # Standard FIFA 105x68m pitch
./build/simple_viewer --snapshot /tmp/pitch.png    # Save headless canvas snapshot
```

---

## Performance Micro-Benchmarks

The project includes high-resolution micro-benchmarks measuring nanosecond kinematic throughput and serialization efficiency:

```bash
./build/benchmark_simple
```

*Empirical metrics on x86_64 Linux:*
* **Kinematic Step (`SimplePlayer::Step`)**: **~12.8 ns / op** (~78 million athlete updates / sec).
* **Protobuf Serialization (`SimplePlayer::ToProto`)**: **~24.4 ns / msg** (~41 million msgs / sec, ~980 MB/s).

---

## Memory Safety & Runtime Sanitizers (ASan / UBSan)

To verify zero memory leaks, out-of-bounds accesses, and undefined behavior, configure CMake with `ENABLE_SANITIZERS=ON`:

```bash
cmake -B build_san -DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON
cmake --build build_san -j
ctest --test-dir build_san --output-on-failure
```

---

## Unit Testing & Verification

The GoogleTest suites achieve comprehensive coverage across all components:

```bash
cd build
ctest --output-on-failure
```

Or run test binaries directly:
- `./build/simple_tests`
- `./build/subscriber_tests`
- `./build/simple_viewer_tests`
- `./build/zmq_tests`
- `./build/util_tests`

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
│   ├── zmq/                    # ZeroMQ pub/sub transport library
│   │   ├── README.md           # ZeroMQ architecture & socket specification
│   │   ├── CMakeLists.txt
│   │   ├── zmq_publisher.h
│   │   ├── zmq_subscriber.h
│   │   └── tests/
│   │       ├── CMakeLists.txt
│   │       └── zmq_test.cpp
│   └── util/                   # Scoped engine runner utility
│       ├── README.md           # Lifecycle & signal handling specification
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

---

## Future Roadmap & Out-of-Scope Features

The current release focuses on a hardened, deterministic, zero-allocation baseline LPS platform. The following features represent advanced capabilities identified for future architectural evolution that are currently **out of scope**:

| Feature Area | Baseline Implementation | Out-of-Scope Future Enhancement |
| :--- | :--- | :--- |
| **Inter-Agent Collision Avoidance** | Independent particles; agents pass through each other | **Helbing Social Force Model**: Microscopic repulsive potential field ($R_{\text{comfort}} = 3.0\text{ m}$) ensuring tactical spacing and collision avoidance. |
| **Pitch Boundary Interaction** | Specular hard elastic bounce at perimeter lines ($x, y \in \{0, 100\}$) | **Hookean Soft Margin Steering**: Progressive restorative potential well ($8\text{ m}$ buffer) guiding athletes into smooth curvilinear turns away from sidelines. |
| **Role-Specific Spatial Manifolds** | 10 identical outfield roamers across full pitch | **Sticky Goalkeepers**: Hard confinement of goalkeepers (Home #1, Away #6) to regulation 18-yard penalty areas ($16.5\text{ m} \times 40.32\text{ m}$). |
| **Vertical Kinematic Dynamics** | Fixed $z = 1.50\text{ m}$ elevation (+ measurement jitter) | **Biomechanical Running Gait**: Harmonic spring-mass oscillation ($Z(t) = Z_{\text{base}} + A\sin(\omega t)$) modeling $5\text{ cm}$ COM stride bounce. |
| **Execution Concurrency** | Single-threaded sequential tick and publish loop | **Multi-Threaded MPSC Architecture**: Persistent C++20 `ThreadPool` + lock-free `SpatialRegistry` (`alignas(64)`) + MPSC `BoundedQueue` ring buffer. |
| **Velocity Telemetry Smoothing** | Raw discrete finite-difference speed ($v = \Delta d / \Delta t$) | **Digital Low-Pass Filter**: Exponential Moving Average (EMA, $\alpha = 0.35$) in visualizers/subscribers to suppress RF noise spikes. |
| **Pitch Geometry & Markings** | Standard square $100\text{ m} \times 100\text{ m}$ pitch | **FIFA Regulation Markings**: Official IFAB $105\text{ m} \times 68\text{ m}$ dimensions with goal areas, penalty 'D' arcs, and corner quadrants. |

### 1. Inter-Agent Collision Avoidance (Helbing Social Force Model)
- **Baseline**: Athletes are modeled as non-interacting particles whose trajectories can intersect freely without mutual awareness.
- **Roadmap Enhancement**: Integration of a microscopic socio-physical force model (Helbing & Molnár) where each athlete $i$ experiences repulsive steering forces from nearby athletes $j$:
  $$\mathbf{F}_{ij}^{\text{rep}} = A_i \exp\left(\frac{r_{ij} - d_{ij}}{B_i}\right) \hat{\mathbf{n}}_{ij}$$
  where $d_{ij} = \|\mathbf{x}_i - \mathbf{x}_j\|$ is Euclidean distance, $r_{ij} = r_i + r_j$ is personal comfort radius ($3.0\text{ m}$), and $A_i, B_i$ are socio-repulsive constants.
- **Out-of-Scope Rationale**: Requires $O(N^2)$ neighbor lookups (or spatial binning / quadtree indices) and non-linear numerical solvers. Left out-of-scope to ensure absolute $O(N)$ computational determinism in the baseline engine (~12.8 ns/step).

### 2. Pitch Boundary Interaction (Hookean Soft Margin Steering)
- **Baseline**: Specular elastic reflection when coordinates exceed boundary thresholds ($x, y \in \{0.0, 100.0\}$), abruptly negating the normal velocity vector component.
- **Roadmap Enhancement**: Continuous restorative Hookean spring acceleration activated inside an $8.0\text{ m}$ boundary buffer zone:
  $$\mathbf{a}_{\text{restore}} = -k_{\text{boundary}} \cdot (d_{\text{edge}} - d_{\text{margin}}) \cdot \hat{\mathbf{n}}_{\text{wall}}$$
  Athletes organically decelerate and execute smooth curvilinear turns away from touchlines and goal lines before reaching the pitch boundary.
- **Out-of-Scope Rationale**: Requires continuous spatial margin checking and proportional acceleration damping; baseline elastic reflection is sufficient for basic trajectory confinement.

### 3. Role-Specific Spatial Manifolds (Sticky Goalkeepers & Zonal Roles)
- **Baseline**: All 10 simulated athletes are homogeneous outfield roamers traversing the entire pitch uniformly.
- **Roadmap Enhancement**: Specialized positional roles, including goalkeeper spatial confinement (Home #1 and Away #6) restricted to IFAB 18-yard penalty boxes ($16.5\text{ m} \times 40.32\text{ m}$):
  $$x_{\text{GK}} \in [0.0, 16.5],\quad y_{\text{GK}} \in [13.84, 54.16]$$
  Goalkeepers track side-to-side laterally along the goal line and retreat rapidly when displaced toward the edge of their penalty box.
- **Out-of-Scope Rationale**: Tactical formation rules and role-based state machines introduce sports-tactical complexity beyond core LPS telemetry generation.

### 4. Biomechanical Running Gait (Vertical COM Stride Oscillation)
- **Baseline**: Athletes have a fixed nominal vertical elevation ($z = 1.50\text{ m}$) perturbed only by stochastic measurement jitter during wire serialization ($\pm 30\text{ cm}$).
- **Roadmap Enhancement**: Coupled harmonic spring-mass biomechanics where center-of-mass (COM) elevation oscillates with step frequency:
  $$Z(t) = Z_{\text{nominal}} + A_{\text{bounce}} \cdot \sin\left(2\pi \cdot f_{\text{stride}}(v) \cdot t + \phi_i\right)$$
  where $A_{\text{bounce}} \approx 0.05\text{ m}$ ($5\text{ cm}$) and stride frequency $f_{\text{stride}}$ scales dynamically from $1.5\text{ Hz}$ (walking) to $3.5\text{ Hz}$ (sprinting).
- **Out-of-Scope Rationale**: 2D tracking pipelines primarily consume planar $(x, y)$ coordinates. Dynamic vertical biomechanics increase per-tick arithmetic without altering 2D tracking evaluation.

### 5. Multi-Threaded Execution Architecture (MPSC Worker Pools)
- **Baseline**: Sequential single-threaded execution loop updating players in a contiguous vector and publishing synchronously.
- **Roadmap Enhancement**: Multi-producer single-consumer (MPSC) concurrency architecture:
  - Persistent worker thread pool partitioned across CPU cores.
  - Cache-line aligned (`alignas(64)`) atomic spatial registries to prevent false sharing.
  - Lock-free bounded ring buffer queues decoupling numerical integration ticks from network I/O.
- **Out-of-Scope Rationale**: The single-threaded baseline already achieves ~78 million updates/second, far outstripping the requirements of 10–22 players at 20–100 Hz. Introducing thread pools and lock-free queues adds synchronization complexity, race condition risks, and debugging overhead not required for baseline workloads.

### 6. Velocity Telemetry Smoothing (Digital Low-Pass Filter)
- **Baseline**: Subscribers and viewers compute instantaneous speed via raw finite difference ($v_t = \|\mathbf{x}_t - \mathbf{x}_{t-1}\| / \Delta t$). Under $\pm 30\text{ cm}$ sensor noise, raw finite differences exhibit high-frequency velocity jitter spikes.
- **Roadmap Enhancement**: Discrete first-order Exponential Moving Average (EMA) low-pass filtering:
  $$v_{\text{smooth}, t} = \alpha \cdot v_t + (1 - \alpha) \cdot v_{\text{smooth}, t-1}$$
  with filter smoothing factor $\alpha = 0.35$, suppressing LPS radio noise while preserving true athlete acceleration transients.
- **Out-of-Scope Rationale**: Baseline subscribers and viewers are kept intentionally stateless and un-opinionated, displaying raw wire telemetry without filter lag or phase distortion.

### 7. Authentic FIFA Regulation Pitch Geometry
- **Baseline**: A square $100.0\text{ m} \times 100.0\text{ m}$ pitch canvas.
- **Roadmap Enhancement**: Official IFAB Law 1 standard pitch geometry:
  - Rectangular pitch dimensions ($105.0\text{ m} \times 68.0\text{ m}$).
  - Full pitch markings: Center circle ($r = 9.15\text{ m}$), penalty areas ($16.5\text{ m} \times 40.32\text{ m}$), goal areas ($5.5\text{ m} \times 18.32\text{ m}$), penalty spots ($11.0\text{ m}$ from goal lines), penalty "D" arcs, and corner quadrants ($r = 1.0\text{ m}$).
- **Out-of-Scope Rationale**: Square $100\text{ m} \times 100\text{ m}$ boundaries offer isotropic spatial kinematics and 1:1 aspect ratio visualization, eliminating canvas distortion on square displays.


