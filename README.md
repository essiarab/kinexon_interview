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

*Speed labels are raw per-tick estimates computed from two consecutive noisy position fixes (±30 cm), so individual readings can exceed the generator's 8.5 m/s cap; see [Velocity Telemetry Smoothing](#6-velocity-telemetry-smoothing-digital-low-pass-filter).*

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
  x_ = std::clamp(x_ + vx_ * dt, 0.0f, field_length_m_);
  y_ = std::clamp(y_ + vy_ * dt, 0.0f, field_width_m_);
  ```
  The field bounds come from `--length` / `--width` (default: `kFieldMax = 100.0f` for both).

### 2. Scalar Speed Clamping vs. Naive Broken Approaches

To enforce biological human sprinting limits without violating physical laws, the engine performs **true scalar magnitude normalization** in [`SimplePlayer::Step`](generator/simple/simple_player.h). It compares the *squared* speed against the squared limit, so the square root is only computed when scaling is actually needed:

```cpp
const float speed_sq = vx_ * vx_ + vy_ * vy_;
constexpr float kMaxVelocitySq = kMaxVelocity * kMaxVelocity;
if (speed_sq > kMaxVelocitySq) {
  const float speed = std::sqrt(speed_sq);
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

   $$
   \text{Speed} = \sqrt{8.5^2 + 8.5^2} = \sqrt{72.25 + 72.25} = \sqrt{144.5} \approx \mathbf{12.02\text{ m/s}} \quad (\approx \mathbf{43.3\text{ km/h}})
   $$

   This exceeds Olympic 100m sprint world records! Independent component clamping produces an artificial **square speed envelope** where diagonal sprinters move $\sqrt{2} \approx 1.414\times$ faster than horizontal/vertical runners.
2. **Heading Vector Distortion (Artificial Steering / Swerving Glitch)**:
   If an athlete accelerates to $v_x = 10.0\text{ m/s}$ and $v_y = 2.0\text{ m/s}$, naive clamping clips $v_x$ to $8.5\text{ m/s}$ while leaving $v_y = 2.0\text{ m/s}$ untouched:
   * **Original Heading Angle**: $\theta = \text{atan2}(2.0, 10.0) = \mathbf{11.3^\circ}$
   * **Distorted Clamped Heading**: $\theta' = \text{atan2}(2.0, 8.5) = \mathbf{13.2^\circ}$
   The athlete unnaturally swerves off course simply because they hit the speed threshold.

#### Why True Scalar Clamping is Physically Sound:
By computing the Euclidean norm $\|\vec{v}\|_2 = \sqrt{v_x^2 + v_y^2}$ and scaling both components by the uniform scalar factor $\alpha = \frac{v_{\max}}{\|\vec{v}\|_2}$:
1. **Direction Angle is 100% Preserved**:

   $$
   \frac{v_y'}{v_x'} = \frac{v_y \cdot \alpha}{v_x \cdot \alpha} = \frac{v_y}{v_x} \implies \theta' = \theta
   $$

   The player continues running in the exact intended direction with zero angular deviation.
2. **Circular (Isotropic) Speed Boundary**:
   Speed is bounded strictly within a circle of radius $v_{\max} = 8.5\text{ m/s}$ in all $360^\circ$ directions.
3. **Concrete Math Example**:
   If an acceleration impulse produces $(v_x, v_y) = (8.0, 6.0)\text{ m/s}$:

   $$
   \text{speed} = \sqrt{8.0^2 + 6.0^2} = \sqrt{64.0 + 36.0} = 10.0\text{ m/s}
   $$

   Scale factor: $\alpha = \frac{8.5}{10.0} = 0.85$.
   Scaled components:

   $$
   v_x' = 8.0 \times 0.85 = \mathbf{6.8\text{ m/s}}, \quad v_y' = 6.0 \times 0.85 = \mathbf{5.1\text{ m/s}}
   $$

   Resulting magnitude:

   $$
   \text{speed}' = \sqrt{6.8^2 + 5.1^2} = \sqrt{46.24 + 26.01} = \sqrt{72.25} = \mathbf{8.5\text{ m/s}}
   $$

### 3. Elastic Boundary Reflection
When an athlete reaches the field perimeter ($L \times W$, default $100.0 \times 100.0\text{ m}$), an elastic collision inverts the normal velocity component:

```cpp
if (x_ <= 0.0f || x_ >= field_length_m_) {
  vx_ = (x_ <= 0.0f ? std::abs(vx_) : -std::abs(vx_));
}
if (y_ <= 0.0f || y_ >= field_width_m_) {
  vy_ = (y_ <= 0.0f ? std::abs(vy_) : -std::abs(vy_));
}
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
  pos->set_x_m(std::clamp(x_ + d_noise(rng), 0.0f, field_length_m_));
  pos->set_y_m(std::clamp(y_ + d_noise(rng), 0.0f, field_width_m_));
  pos->set_z_m(std::max(0.0f, z_ + d_noise(rng)));
}
```

* **Noise Magnitude**: `kNoiseMagnitudeM = 0.30f` ($\pm 30\text{ cm}$ spatial jitter envelope).
* **Boundary Safe**: Clamping to `[0, field_length_m_]` / `[0, field_width_m_]` ensures simulated noise near the sidelines never projects coordinates outside the field boundary lines.
* **Effect on Derived Speed**: Subscribers and the viewer compute speed from two consecutive noisy fixes 0.1 s apart, so the noise alone produces apparent speeds of a few m/s even for a stationary athlete (see [Velocity Telemetry Smoothing](#6-velocity-telemetry-smoothing-digital-low-pass-filter)).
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
| **`ZmqTests`** | [`lib/zmq/tests/zmq_test.cpp`](lib/zmq/tests/zmq_test.cpp) | 10 automated unit & integration tests covering socket options, zero-linger rebinding, non-blocking polling, corrupted payload rejection, streaming packet order, and error propagation on closed sockets. |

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

## Multi-Stadium Platform & Pluggable Architecture

The visualizer features a modular, pitch-agnostic architecture based on the Strategy Pattern:

```mermaid
classDiagram
    class IPitchRenderer {
        <<interface>>
        +Name() string
        +CliFlag() string
        +DefaultLengthM() float
        +DefaultWidthM() float
        +DefaultScalePxPerM() float
        +BackgroundColor() cv::Scalar
        +DrawPitch(canvas, config) void
    }
    class StandardPitchRenderer {
        +DrawPitch(canvas, config) void
    }
    class FifaPitchRenderer {
        +DrawPitch(canvas, config) void
    }
    class NbaCourtRenderer {
        +DrawPitch(canvas, config) void
    }
    class PitchPainter {
        -canvas: cv::Mat&
        -config: SimpleViewConfig&
        +DrawLineM(x1, y1, x2, y2, color, thickness)
        +DrawRectM(x1, y1, x2, y2, color, thickness)
        +DrawFilledRectM(x1, y1, x2, y2, color)
        +DrawCircleM(cx, cy, radius_m, color, thickness)
        +DrawSpotM(cx, cy, color, radius_px)
        +DrawArcM(cx, cy, radius_m, start_deg, end_deg, color, thickness)
    }

    IPitchRenderer <|.. StandardPitchRenderer
    IPitchRenderer <|.. FifaPitchRenderer
    IPitchRenderer <|.. NbaCourtRenderer
    IPitchRenderer ..> PitchPainter : utilizes
```

### Separation of Concerns
1. **Generator is Sport-Agnostic**: The generator (`SimpleEngine` / `SimplePlayer`) only consumes real-world metric dimensions (`--length` and `--width`). Kinematic boundary reflections, position clamping, and measurement noise envelopes scale dynamically to whatever dimensions are provided. Sport flags like `--fifa` or `--nba` are silently ignored.
2. **Viewer is Stadium-Aware**: Stadium presets, authentic surface colors, and sport regulation geometry are encapsulated entirely within `viewer/simple/`.
3. **Runner Translates Presets**: The orchestration runner (`run.sh` / `run.ps1`) translates sport flags into explicit metric dimensions for the generator while passing the stadium preset flag to the viewer.

### Supported Stadium Gallery

| Stadium Preset | CLI Flag | Dimensions | Scale | Key Visual Features |
| :--- | :--- | :--- | :--- | :--- |
| **Standard Pitch** | `--standard` | $100.0\text{ m} \times 100.0\text{ m}$ | $8\text{ px/m}$ | Crisp grass turf (`#164416`), perimeter lines, halfway line, center circle ($r = 9.15\text{ m}$), center spot. |
| **FIFA Soccer Pitch** | `--fifa` | $105.0\text{ m} \times 68.0\text{ m}$ | $10\text{ px/m}$ | 10 alternating mown lawn stripes, 18-yard penalty areas ($16.5\times 40.32\text{ m}$), 6-yard goal areas ($5.5\times 18.32\text{ m}$), penalty spots ($11\text{ m}$), penalty arcs ($r = 9.15\text{ m}$), corner quadrants ($r = 1\text{ m}$), external goal nets. |
| **NBA Basketball Court** | `--nba` | $28.65\text{ m} \times 15.24\text{ m}$<br/>($94\text{ ft} \times 50\text{ ft}$) | $28\text{ px/m}$ | Two-tone arena palette: Royal Blue (`#184C9E`) playing surface, Crimson Red (`#B83038`) perimeter apron/keys/jump circle, solid/dashed free-throw circles, key rebounding ticks, 3-point arcs with corner straights, restricted arcs, backboards & rims. |

#### FIFA Regulation Pitch (`--fifa`, 105x68m, 1150x780 px)
<p align="center">
  <img src="docs/images/stadium_fifa.png" alt="FIFA regulation pitch with 10 tracked athletes" width="90%" />
</p>

#### NBA Basketball Court (`--nba`, 28.65x15.24m, 902x527 px)
<p align="center">
  <img src="docs/images/stadium_nba.png" alt="NBA basketball court with 10 tracked athletes" width="80%" />
</p>

On the small NBA court the same 25-point trails cover a much larger share of the playing area, since athletes move at the same speeds as on a soccer pitch.

All three screenshots were produced by running the generator for 30 seconds with matching dimensions and a headless viewer snapshot, e.g. for FIFA:
```bash
./build/simple --length 105 --width 68 &
./build/simple_viewer --fifa --snapshot docs/images/stadium_fifa.png --duration 30
kill %1
```
(`./run.sh --fifa --viewer --snapshot stadium_fifa.png --duration 30` does the same in one step.)

---

## Extending the Platform: How to Define a New Stadium

Adding a new athletic field or court (e.g. Tennis, Ice Hockey, Rugby, Handball) requires zero changes to core libraries or the generator. Follow these 5 steps:

### Step 1: Create the Pitch Renderer Header
Create a new header in `viewer/simple/` (e.g. `viewer/simple/tennis.h`) implementing `IPitchRenderer`:

```cpp
// viewer/simple/tennis.h
#ifndef KINEXON_SIMPLE_TENNIS_PITCH_H_
#define KINEXON_SIMPLE_TENNIS_PITCH_H_

#include "pitch_renderer.h"

namespace kinexon {
namespace simple_viewer {

class TennisCourtRenderer final : public IPitchRenderer {
 public:
  [[nodiscard]] std::string Name() const override { return "Tennis Court (23.77x10.97m)"; }
  [[nodiscard]] std::string CliFlag() const override { return "--tennis"; }
  [[nodiscard]] float DefaultLengthM() const override { return 23.77f; }
  [[nodiscard]] float DefaultWidthM() const override { return 10.97f; }
  [[nodiscard]] float DefaultScalePxPerM() const override { return 30.0f; }
  [[nodiscard]] cv::Scalar BackgroundColor() const override { return {40, 110, 50}; }

  void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) const override {
    // 1. Fill base court surface
    canvas.setTo(BackgroundColor());

    // 2. Use PitchPainter for metric coordinate geometry (meters -> screen pixels)
    PitchPainter painter(canvas, config);
    const float len = config.FieldLengthM();
    const float wid = config.FieldWidthM();

    // Perimeter boundary
    painter.DrawRectM(0.0f, 0.0f, len, wid, Palette::kWhiteLines, 2);

    // Net line at mid-court
    const float mid_x = len / 2.0f;
    painter.DrawLineM(mid_x, 0.0f, mid_x, wid, cv::Scalar(200, 200, 200), 3);

    // Service boxes, tramlines, and center service line...
    constexpr float kSinglesMargin = 1.37f;
    painter.DrawLineM(0.0f, kSinglesMargin, len, kSinglesMargin, Palette::kWhiteLines, 2);
    painter.DrawLineM(0.0f, wid - kSinglesMargin, len, wid - kSinglesMargin, Palette::kWhiteLines, 2);
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_TENNIS_PITCH_H_
```

New code must pass the CI `clang-tidy` job (see [Code Quality](#code-quality-formatting--static-analysis)); the example above follows the house style it enforces.

### Step 2: Leverage the `PitchPainter` Geometry Toolkit
The `PitchPainter` helper utility provides high-level geometric primitives defined in real-world meters:
* `painter.DrawLineM(x1, y1, x2, y2, color, thickness)`: Metric line segment.
* `painter.DrawRectM(x1, y1, x2, y2, color, thickness)`: Hollow metric rectangle.
* `painter.DrawFilledRectM(x1, y1, x2, y2, color)`: Solid filled metric rectangle.
* `painter.DrawCircleM(cx, cy, radius_m, color, thickness)`: Metric circle.
* `painter.DrawSpotM(cx, cy, color, radius_px)`: Fixed-radius center spot.
* `painter.DrawArcM(cx, cy, radius_m, start_deg, end_deg, color, thickness)`: Elliptical arc.
* `painter.DrawDashedArcM(cx, cy, radius_m, start_deg, end_deg, step_deg, dash_deg, color, thickness)`: Dashed arc.

### Step 3: Register in the Stadium Factory
In `viewer/simple/stadium_preset.h`:
1. Include your header: `#include "tennis.h"`
2. Add a case to `CreatePitchRendererFromFlag(const std::string& flag)`:
   ```cpp
   if (flag == "--tennis" || flag == "tennis") {
     return std::make_unique<TennisCourtRenderer>();
   }
   ```
3. Optional, for a runtime hotkey: add `kTennis` to `enum class StadiumType`, a matching case in `SimpleViewerEngine::SwitchPitch`, and a key in `InputController::Translate`.

### Step 4: Add Viewer Configuration Preset
In `viewer/simple/simple_view_config.h`:
1. Add a preset helper:
   ```cpp
   void SetTennis() {
     field_length_m_ = 23.77f;
     field_width_m_ = 10.97f;
     scale_px_per_m_ = 30.0f;
     stadium_flag_ = "--tennis";
     stadium_name_ = "Tennis Court (23.77x10.97m)";
     RecalculateDimensions();
   }
   ```
2. Add a matching branch to `ClassifyStadium()` so that `--length 23.77 --width 10.97` is also recognized as the tennis preset instead of a custom pitch.

And in `viewer/simple/command_line_parser.h`, add flag matching to `CommandLineParser::Parse()` next to the other presets (unknown flags are rejected, so this step is required):
   ```cpp
   } else if (norm_arg == "--tennis") {
     config.SetTennis();
   }
   ```

### Step 5: Add Runner Script Dimension Translation
In `run.sh`:
```bash
--tennis)
    FIELD_LEN=23.77
    FIELD_WID=10.97
    STADIUM_FLAG="--tennis"
    shift
    ;;
```
And in `run.ps1`:
```powershell
[switch]$Tennis,
...
if ($Tennis) { $argsList += "--tennis" }
```

That's it! Your new stadium is immediately available via `./run.sh --tennis --viewer` or `simple_viewer --tennis`.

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

Line coverage is measured with GCC 13 and `gcovr` over the generator, subscriber, viewer, and `lib/`, including their tests: **3,450 / 3,461 lines execute (99.7%)**. Every production source line is executed except two closing braces, of `SimpleViewerEngine::RenderFrame()` and `CreateCustomPlayers()`, which gcov attributes to compiler-generated exception-cleanup paths. The other nine unexecuted lines are defensive failure branches inside the tests themselves.

```bash
# Execute full CTest suite (21/21 tests pass):
ctest --test-dir build --output-on-failure --timeout 300

# Coverage build:
cmake -B build_cov -DCMAKE_BUILD_TYPE=Debug -DENABLE_COVERAGE=ON
cmake --build build_cov -j && ctest --test-dir build_cov --timeout 300

# Generate line coverage report:
gcovr --gcov-executable gcov-13 -r . --filter 'generator/' --filter 'viewer/' --filter 'subscriber/' --filter 'lib/' --txt
```

Individual test executables (162 GoogleTest cases in total):
- `./build/simple_tests` — 30 tests (generator kinematics, bounds, proto serialization, CLI parsing, lifecycle)
- `./build/subscriber_tests` — 18 tests (packet ingestion, velocity derivation, monotonicity guard)
- `./build/simple_viewer_tests` — 99 tests (CLI parsing, coordinate projections, stadium presets, chevrons, key decoding, snapshots, HUD, interactive lifecycle)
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

The current release focuses on a hardened, deterministic, zero-allocation baseline LPS platform. The following features represent advanced capabilities identified for future architectural evolution that are currently **out of scope**:

| Feature Area | Baseline Implementation | Out-of-Scope Future Enhancement |
| :--- | :--- | :--- |
| **Inter-Agent Collision Avoidance** | Independent particles; agents pass through each other | **Helbing Social Force Model**: Microscopic repulsive potential field (3.0 m comfort radius) ensuring tactical spacing and collision avoidance. |
| **Pitch Boundary Interaction** | Specular hard elastic bounce at the field perimeter lines | **Hookean Soft Margin Steering**: Progressive restorative potential well (8.0 m buffer) guiding athletes into smooth curvilinear turns away from sidelines. |
| **Role-Specific Spatial Manifolds** | Identical outfield roamers (default 10) across the full field | **Sticky Goalkeepers**: Hard confinement of goalkeepers (Home #1, Away #6) to regulation 18-yard penalty areas (16.5 m × 40.32 m). |
| **Vertical Kinematic Dynamics** | Fixed z = 1.50 m elevation (+ measurement jitter) | **Biomechanical Running Gait**: Harmonic spring-mass oscillation modeling 5 cm COM stride bounce. |
| **Execution Concurrency** | Single-threaded sequential tick and publish loop | **Multi-Threaded MPSC Architecture**: Persistent C++20 `ThreadPool` + lock-free `SpatialRegistry` (`alignas(64)`) + MPSC `BoundedQueue` ring buffer. |
| **Velocity Telemetry Smoothing** | Raw discrete finite-difference speed ($v = \Delta d / \Delta t$) | **Digital Low-Pass Filter**: Exponential Moving Average (EMA, alpha = 0.35) in visualizers/subscribers to suppress RF noise spikes. |

### 1. Inter-Agent Collision Avoidance (Helbing Social Force Model)
* **Baseline**: Athletes are modeled as non-interacting particles whose trajectories can intersect freely without mutual awareness.
* **Roadmap Enhancement**: Integration of a microscopic socio-physical force model (Helbing & Molnár) where each athlete $i$ experiences repulsive steering forces from nearby athletes $j$:

$$
\mathbf{F}_{ij}^{\text{rep}} = A_i \exp\left(\frac{r_{ij} - d_{ij}}{B_i}\right) \hat{\mathbf{n}}_{ij}
$$

  where:
  * $d_{ij} = \|\mathbf{x}_i - \mathbf{x}_j\|$ is Euclidean distance.
  * $r_{ij} = r_i + r_j$ is personal comfort radius (3.0 m).
  * $A_i$ and $B_i$ are socio-repulsive constants.
* **Out-of-Scope Rationale**: Requires $O(N^2)$ neighbor lookups (or spatial binning / quadtree indices) and non-linear numerical solvers. Left out-of-scope to ensure absolute $O(N)$ computational determinism in the baseline engine (~1.1 ns per athlete step).

### 2. Pitch Boundary Interaction (Hookean Soft Margin Steering)
* **Baseline**: Specular elastic reflection when coordinates reach the field boundaries ($0$ and $L$ / $W$), abruptly negating the normal velocity vector component.
* **Roadmap Enhancement**: Continuous restorative Hookean spring acceleration activated inside an 8.0 m boundary buffer zone:

$$
\mathbf{a}_{\text{restore}} = -k_{\text{boundary}} \cdot (d_{\text{edge}} - d_{\text{margin}}) \cdot \hat{\mathbf{n}}_{\text{wall}}
$$

  Athletes organically decelerate and execute smooth curvilinear turns away from touchlines and goal lines before reaching the pitch boundary.
* **Out-of-Scope Rationale**: Requires continuous spatial margin checking and proportional acceleration damping; baseline elastic reflection is sufficient for basic trajectory confinement.

### 3. Role-Specific Spatial Manifolds (Sticky Goalkeepers & Zonal Roles)
* **Baseline**: All simulated athletes (default 10) are homogeneous outfield roamers traversing the entire field uniformly.
* **Roadmap Enhancement**: Specialized positional roles, including goalkeeper spatial confinement (Home #1 and Away #6) restricted to IFAB 18-yard penalty boxes (16.5 m × 40.32 m):

$$
x_{\text{GK}} \in [0.0, 16.5], \quad y_{\text{GK}} \in [13.84, 54.16]
$$

  Goalkeepers track side-to-side laterally along the goal line and retreat rapidly when displaced toward the edge of their penalty box.
* **Out-of-Scope Rationale**: Tactical formation rules and role-based state machines introduce sports-tactical complexity beyond core LPS telemetry generation.

### 4. Biomechanical Running Gait (Vertical COM Stride Oscillation)
* **Baseline**: Athletes have a fixed nominal vertical elevation ($z = 1.50$ m) perturbed only by stochastic measurement jitter during wire serialization (±30 cm).
* **Roadmap Enhancement**: Coupled harmonic spring-mass biomechanics where center-of-mass (COM) elevation oscillates with step frequency:

$$
Z(t) = Z_{\text{nominal}} + A_{\text{bounce}} \cdot \sin\left(2\pi \cdot f_{\text{stride}}(v) \cdot t + \phi_i\right)
$$

  where $A_{\text{bounce}} \approx 0.05$ m (5 cm) and stride frequency $f_{\text{stride}}$ scales dynamically from 1.5 Hz (walking) to 3.5 Hz (sprinting).
* **Out-of-Scope Rationale**: 2D tracking pipelines primarily consume planar $(x, y)$ coordinates. Dynamic vertical biomechanics increase per-tick arithmetic without altering 2D tracking evaluation.

### 5. Multi-Threaded Execution Architecture (MPSC Worker Pools)
* **Baseline**: Sequential single-threaded execution loop updating players in a contiguous vector and publishing synchronously.
* **Roadmap Enhancement**: Multi-producer single-consumer (MPSC) concurrency architecture:
  * Persistent worker thread pool partitioned across CPU cores.
  * Cache-line aligned (`alignas(64)`) atomic spatial registries to prevent false sharing.
  * Lock-free bounded ring buffer queues decoupling numerical integration ticks from network I/O.
* **Out-of-Scope Rationale**: The single-threaded baseline already achieves roughly 900 million athlete updates per second (see [Performance Micro-Benchmarks](#performance-micro-benchmarks)), far outstripping the requirements of 10–22 players at 20–100 Hz. Introducing thread pools and lock-free queues adds synchronization complexity, race condition risks, and debugging overhead not required for baseline workloads.

### 6. Velocity Telemetry Smoothing (Digital Low-Pass Filter)
* **Baseline**: Subscribers and viewers compute instantaneous speed via raw finite difference:

$$
v_t = \frac{\|\mathbf{x}_t - \mathbf{x}_{t-1}\|}{\Delta t}
$$

  Under ±30 cm sensor noise, raw finite differences exhibit high-frequency velocity jitter spikes.
* **Roadmap Enhancement**: Discrete first-order Exponential Moving Average (EMA) low-pass filtering:

$$
v_{\text{smooth}, t} = \alpha \cdot v_t + (1 - \alpha) \cdot v_{\text{smooth}, t-1}
$$

  with filter smoothing factor $\alpha = 0.35$, suppressing LPS radio noise while preserving true athlete acceleration transients.
* **Out-of-Scope Rationale**: Baseline subscribers and viewers are kept intentionally stateless and un-opinionated, displaying raw wire telemetry without filter lag or phase distortion.
