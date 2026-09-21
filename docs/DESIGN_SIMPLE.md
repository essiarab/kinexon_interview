# System Design: Simple LPS Tracking Pipeline

**A streamlined reference for the Simple Generator, Telemetry Subscriber, and Baseline Pitch Viewer.**

---

## 1. High-Level Pipeline Architecture

The baseline LPS simulation pipeline consists of three lightweight, decoupled components communicating over ZeroMQ IPC sockets (`tcp://localhost:5556`):

<p align="center">
  <img src="images/simple_architecture_diagram.svg" alt="Simple LPS Tracking Pipeline Architecture" width="100%" style="max-width:940px; border-radius:10px; box-shadow:0 8px 24px rgba(0,0,0,0.3);" />
</p>

1. **Simple Generator (`simple`):** Single-threaded, zero-allocation 10 Hz generator modeling 10 independent athletes roaming a standard $100\text{ m} \times 100\text{ m}$ pitch.
2. **Telemetry Subscriber (`subscriber`):** Headless stream auditor deserializing Protocol Buffers packets in-place and deriving instantaneous velocity vectors with $O(1)$ single-pass hash lookups.
3. **Simple Pitch Viewer (`simple_viewer`):** Lightweight OpenCV 2D visualizer rendering athlete positions, historical breadcrumb trails, and real-time telemetry metrics on a high-contrast pitch canvas.

---

## 2. 30-Second Steady-State Baseline Simulation

The simple simulation was executed continuously for 30 full seconds, capturing steady-state agent wandering, velocity clamping, and boundary interactions:

<p align="center">
  <img src="images/architecture_simple_30s.png" alt="Simple Generator 30-Second Steady-State Simulation" width="100%" style="max-width:850px; border-radius:8px; box-shadow:0 4px 16px rgba(0,0,0,0.25);" />
</p>

### Key Characteristics after 30 Seconds:
- **Pitch Dimensions:** Standard square pitch ($100.0\text{ m} \times 100.0\text{ m}$) at $8.0\text{ px/m}$ resolution ($900\times 900\text{ px}$ canvas).
- **Unconstrained Random Walk:** All 10 athletes roam the entire pitch independently.
- **Velocity Clamping:** Speeds are strictly bounded below biological sprint limits ($v_{\max} = 8.5\text{ m/s} \approx 30.6\text{ km/h}$).
- **Historical Breadcrumb Trails:** 25-step fading motion trails depict continuous trajectory curvature.
- **Compact Wire Payload:** Transmits pure `Position` coordinates, minimizing network payload footprint.

---

## 3. Simple Generator Architecture (`simple`)

The simple generator ([`generator/simple/main.cpp`](generator/simple/main.cpp)) is engineered for deterministic microsecond execution without dynamic heap memory overhead, structured across modular components:

### 3.1 Modular Component Architecture
1. **Athlete Entity ([`generator/simple/simple_player.h`](generator/simple/simple_player.h)):**
   `SimplePlayer` is an encapsulated, thread-safe C++ class protecting position and velocity invariants behind private members and const accessors. Kinematic distributions are stack-allocated, ensuring pure reentrancy without static shared state:
   ```cpp
   class SimplePlayer {
    public:
     SimplePlayer() = default;
     SimplePlayer(uint64_t id, float x, float y, float z = 1.5f, float vx = 0.0f, float vy = 0.0f);

     void Step(float dt, std::mt19937& rng);
     void ToProto(Position& out, uint64_t ts_ms, std::mt19937& rng) const;

     uint64_t Id() const;
     float X() const; float Y() const; float Z() const;
     float Vx() const; float Vy() const; float Speed() const;
   };
   ```
2. **ZeroMQ RAII Publisher ([`lib/zmq/zmq_publisher.h`](lib/zmq/zmq_publisher.h)):**
   Encapsulates context, `sndhwm` (1000), `linger = 0`, socket binding, and schema-agnostic templated wire serialization without intermediate heap allocations, provided as a reusable transport library (`kinexon_zmq`):
   ```cpp
   class ZmqPublisher {
    public:
     explicit ZmqPublisher(const std::string& endpoint = "tcp://*:5556");
     template <typename ProtoMessage>
     void Send(const ProtoMessage& msg);
     zmq::socket_t& RawSocket();
   };
   ```
3. **Simulation Engine Runner ([`generator/simple/simple_engine.h`](generator/simple/simple_engine.h)):**
   Orchestrates default athletes (`CreateDefaultPlayers()`), drift-free 10.00 Hz timing loop (`std::this_thread::sleep_until`), atomic lifecycle management (`running_`), and clean termination via `Stop()`:
   ```cpp
   class SimpleEngine {
    public:
     explicit SimpleEngine(std::string endpoint = "tcp://*:5556");
     void Step();
     int Run();
     void Stop();
     bool IsRunning() const;
     const std::array<SimplePlayer, kNumSensors>& Players() const;
   };
   ```

### 3.2 Ultra-Lean Main Entry Point ([`generator/simple/main.cpp`](generator/simple/main.cpp))
With engine logic, CLI parsing, and POSIX signal management (`SIGINT`/`SIGTERM`) self-contained, the application entry point is a concise, robust dispatcher:
```cpp
#include "simple_engine.h"

int main(int argc, char* argv[]) {
  const auto config = kinexon::ParseSimpleGeneratorCommandLine(argc, argv);
  if (config.help_requested) {
    kinexon::PrintSimpleGeneratorUsage(argv[0]);
    return 0;
  }
  if (config.error) {
    std::cerr << "Error: " << config.error_msg << "\n\n";
    kinexon::PrintSimpleGeneratorUsage(argv[0]);
    return 1;
  }
  return kinexon::SimpleEngine(config).Run();
}
```

### 3.3 Kinematics, Velocity Momentum & Measurement Noise
Each athlete state $(x, y, v_x, v_y)$ is integrated on every tick ($f = 10\text{ Hz}$, $\Delta t = 100\text{ ms}$) through a 4-stage numerical pipeline in [`generator/simple/simple_player.h`](../generator/simple/simple_player.h):

#### 3.3.1 The 2-Step Motion Update Chain ($a \to v \to x$)
The generator employs a **semi-implicit Euler integration scheme**. Randomness is injected into the second derivative (acceleration), which propagates down to velocity and position:

$$\mathbf{a}_t \xrightarrow{\text{integrates to}} \mathbf{v}_{t+1} \xrightarrow{\text{integrates to}} \mathbf{x}_{t+1}$$

1. **Stochastic Acceleration Impulse:**
   Random planar accelerations are sampled from a zero-mean uniform distribution:
   $$a_x \sim \mathcal{U}(-a_{\max}, +a_{\max}), \quad a_y \sim \mathcal{U}(-a_{\max}, +a_{\max}), \quad a_{\max} = 3.5\text{ m/s}^2$$
2. **Velocity Update & Momentum Persistence:**
   $$v_x(t + \Delta t) = v_x(t) + a_x \Delta t$$
   $$v_y(t + \Delta t) = v_y(t) + a_y \Delta t$$
   *Physical Significance*: The entity persists velocity components (`vx_`, `vy_`) between steps rather than accelerations. When acceleration is negligible, athletes naturally coast forward with continuous linear momentum, generating realistic curvilinear locomotion instead of disjointed random teleportation.

#### 3.3.2 Speed Clamping: True Scalar Normalization vs. Naive Component Clamping
To enforce biological human sprinting limits ($v_{\max} = 8.5\text{ m/s} \approx 30.6\text{ km/h}$) without skewing kinematics, the engine evaluates scalar speed via the Euclidean $L_2$ norm:

$$\|\mathbf{v}\|_2 = \sqrt{v_x^2 + v_y^2}$$

##### The Broken Alternative: Independent Component Clamping
A naive approach would clamp Cartesian components independently:
$$\begin{cases} v_x \leftarrow \text{clamp}(v_x, -v_{\max}, +v_{\max}) \\ v_y \leftarrow \text{clamp}(v_y, -v_{\max}, +v_{\max}) \end{cases}$$

This creates two critical physical violations:
1. **The Diagonal Speed Cheat (+41.4% Unphysical Boost):**
   When an athlete sprints diagonally at $(v_x, v_y) = (8.5, 8.5)\text{ m/s}$, neither component violates the clamp bounds. However, their true velocity magnitude is:
   $$\|\mathbf{v}\|_2 = \sqrt{8.5^2 + 8.5^2} = \sqrt{144.5} \approx \mathbf{12.02\text{ m/s}} \quad (\approx \mathbf{43.3\text{ km/h}})$$
   This generates an artificial **square velocity envelope** where diagonal sprinters outpace Olympic sprinters ($\sqrt{2} \approx 1.414\times$ faster than cardinal directions).
2. **Heading Angle Distortion (Steering Glitch):**
   If an athlete reaches $(v_x, v_y) = (10.0, 2.0)\text{ m/s}$, independent clamping reduces $v_x \to 8.5$ while leaving $v_y = 2.0$. The trajectory angle shifts:
   $$\theta_{\text{original}} = \text{atan2}(2.0, 10.0) = \mathbf{11.3^\circ} \;\longrightarrow\; \theta_{\text{clamped}} = \text{atan2}(2.0, 8.5) = \mathbf{13.2^\circ}$$
   The athlete unnaturally swerves off course simply because they hit the velocity cap.

##### The Physically Sound Solution: True Scalar Normalization
The engine calculates scalar speed using [`std::hypot(vx_, vy_)`](../generator/simple/simple_player.h) (which prevents intermediate IEEE-754 overflow/underflow) and scales the 2D vector uniformly:

$$\mathbf{v} \leftarrow \begin{cases} \mathbf{v} \cdot \dfrac{v_{\max}}{\|\mathbf{v}\|_2} & \text{if } \|\mathbf{v}\|_2 > v_{\max} \\ \mathbf{v} & \text{otherwise} \end{cases}$$

1. **Angular Invariance (Zero Swerving):**
   $$\frac{v_y'}{v_x'} = \frac{v_y \cdot \frac{v_{\max}}{\|\mathbf{v}\|_2}}{v_x \cdot \frac{v_{\max}}{\|\mathbf{v}\|_2}} = \frac{v_y}{v_x} \implies \theta' = \theta$$
   The movement direction vector is preserved with mathematical perfection.
2. **Isotropic (Circular) Velocity Limit:**
   Maximum speed is bounded by an exact circle of radius $8.5\text{ m/s}$ in all $360^\circ$ directions.
3. **Numerical Example:**
   Given $(v_x, v_y) = (8.0, 6.0)\text{ m/s}$:
   $$\|\mathbf{v}\|_2 = \sqrt{8.0^2 + 6.0^2} = 10.0\text{ m/s} > 8.5\text{ m/s}$$
   $$\alpha = \frac{8.5}{10.0} = 0.85 \implies v_x' = 8.0 \times 0.85 = \mathbf{6.8\text{ m/s}}, \quad v_y' = 6.0 \times 0.85 = \mathbf{5.1\text{ m/s}}$$
   $$\|\mathbf{v}'\|_2 = \sqrt{6.8^2 + 5.1^2} = \sqrt{46.24 + 26.01} = \sqrt{72.25} = \mathbf{8.5\text{ m/s}}$$

#### 3.3.3 Position Integration & Elastic Boundary Reflection
The position is integrated along the updated velocity vector:

$$x(t + \Delta t) = \text{clamp}(x(t) + v_x(t + \Delta t) \Delta t, \, 0, \, 100)$$
$$y(t + \Delta t) = \text{clamp}(y(t) + v_y(t + \Delta t) \Delta t, \, 0, \, 100)$$

When an athlete reaches the pitch boundary line ($x \le 0 \lor x \ge 100$ or $y \le 0 \lor y \ge 100$), an elastic collision inverts the normal velocity component:

$$\begin{cases} v_x \leftarrow -|v_x| & \text{if } x \ge 100 \\ v_x \leftarrow +|v_x| & \text{if } x \le 0 \end{cases}, \qquad \begin{cases} v_y \leftarrow -|v_y| & \text{if } y \ge 100 \\ v_y \leftarrow +|v_y| & \text{if } y \le 0 \end{cases}$$

#### 3.3.4 Spatial Telemetry Measurement Noise Jitter
To faithfully replicate radio-frequency tracking inaccuracies (such as UWB multipath and tag antenna orientation jitter), spatial noise is injected during Protocol Buffers serialization in `SimplePlayer::ToProto`:

$$\tilde{x} = \text{clamp}(x + \delta_x, \, 0, \, 100), \quad \delta_x \sim \mathcal{U}(-\epsilon, +\epsilon)$$
$$\tilde{y} = \text{clamp}(y + \delta_y, \, 0, \, 100), \quad \delta_y \sim \mathcal{U}(-\epsilon, +\epsilon)$$
$$\tilde{z} = \max(0, \, z + \delta_z), \quad \delta_z \sim \mathcal{U}(-\epsilon, +\epsilon)$$

* **Jitter Envelope**: $\epsilon = 0.30\text{ m}$ ($\pm 30\text{ cm}$).
* **Boundary Invariant**: Clamping guarantees coordinates in transmitted packets never breach pitch lines.
* **Separation of Physical State and Sensor Jitter**: `ToProto` is a `const` member function. The ground-truth coordinates (`x_`, `y_`, `z_`) remain mathematically pure, preventing measurement noise from accumulating or corrupting physical integration across subsequent time steps.

---

## 4. Subscriber Architecture (`subscriber`)

The telemetry subscriber ([`subscriber/main.cpp`](subscriber/main.cpp)) provides low-latency console monitoring with zero dynamic allocations in the hot path.

### 4.1 Modular Subscriber Logic & RAII Socket
State tracking, ZeroMQ subscription, and velocity derivation are organized into clean modular components under `subscriber/`:
- **Encapsulated State Definition ([`subscriber/sensor_state.h`](subscriber/sensor_state.h)):**
  ```cpp
  struct SensorState {
    uint64_t last_ts{0};
    float last_x{0.0f}, last_y{0.0f};

    double Update(uint64_t ts, float x, float y);
    double Update(const Position& msg);

    uint64_t LastTimestampMs() const;
    float LastX() const; float LastY() const;
  };
  ```
- **ZeroMQ RAII Subscriber ([`lib/zmq/zmq_subscriber.h`](lib/zmq/zmq_subscriber.h)):**
  Connects to the endpoint, sets `linger = 0`, subscribes to all topics (`""`), catches `EINTR` signal interruptions gracefully, and deserializes directly into any Protobuf message type, provided as part of `kinexon_zmq`:
  ```cpp
  class ZmqSubscriber {
   public:
    explicit ZmqSubscriber(const std::string& endpoint = "tcp://localhost:5556");
    template <typename ProtoMessage>
    bool Recv(ProtoMessage& msg, zmq::recv_flags flags = zmq::recv_flags::none);
    zmq::socket_t& RawSocket();
  };
  ```
- **Subscriber Engine ([`subscriber/subscriber_engine.h`](subscriber/subscriber_engine.h)):**
  Provides single-tick processing (`Step()`), 250ms socket receive timeout for responsive polling, atomic lifecycle management (`running_`), customizable telemetry callback (`TelemetryHandler`), and clean termination (`Stop()` / `IsRunning()`).

### 4.2 Single-Pass State Tracking & Velocity Calculation
To derive speed across ticks, the subscriber stores the previous fix in an `std::unordered_map<uint64_t, SensorState>` via direct bucket access:
```cpp
const double speed = history_[msg.sensorid()].Update(msg);
```
- **Single Hash Computation:** Resolves the bucket index exactly once per packet.
- **Robust Monotonicity Guard:** `if (last_ts > 0 && ts > last_ts)` prevents division-by-zero or negative time deltas if packets arrive out of sequence.
- **Hypotenuse Stability:** `std::hypot` eliminates intermediate floating-point overflow/underflow.

### 4.3 Ultra-Lean Main Entry Point ([`subscriber/main.cpp`](subscriber/main.cpp))
Directly includes `subscriber_engine.h` and invokes `SubscriberEngine::Run()`, which self-contains POSIX signal management (`SIGINT`/`SIGTERM`):
```cpp
#include <string>
#include "subscriber_engine.h"

int main(int argc, char* argv[]) {
  const std::string endpoint = (argc > 1) ? argv[1] : "tcp://localhost:5556";
  return kinexon::SubscriberEngine(endpoint).Run();
}
```

### 4.4 Formatted Output
Prints real-time aligned console telemetry via `std::printf`:
```text
Sensor 01 | t=15200ms | pos: ( 45.21,  32.10, 1.50)m | speed: 4.82 m/s
Sensor 02 | t=15200ms | pos: ( 88.14,  14.20, 1.52)m | speed: 2.15 m/s
```

---

## 5. Simple Viewer Architecture (`simple_viewer`)

The dedicated minimalist viewer ([`viewer/simple/main.cpp`](viewer/simple/main.cpp)) consumes the ZeroMQ stream and renders real-time tracking with zero dynamic reflection overhead, decomposed into modular components:

### 5.1 Modular Component Architecture
1. **Pitch Display & Coordinate Projection ([`viewer/simple/simple_view_config.h`](viewer/simple/simple_view_config.h)):**
   Encapsulates display geometry, canvas resolution, command-line parsing (`ParseSimpleViewerCommandLine`), stadium preset helpers (`SetFifa()`, `SetNba()`, `SetStandard()`), and metric-to-screen coordinate mapping (`ToScreen()`, `ToPixels()`, `PitchRectPx()`).
2. **Pluggable Pitch Strategy & Metric Painter ([`viewer/simple/pitch_renderer.h`](viewer/simple/pitch_renderer.h)):**
   Defines the abstract strategy interface `IPitchRenderer` decoupling pitch rendering from visualizer orchestration, and the `PitchPainter` geometry toolkit mapping real-world metric drawing primitives (`DrawLineM`, `DrawRectM`, `DrawFilledRectM`, `DrawCircleM`, `DrawSpotM`, `DrawArcM`) directly into canvas pixel space.
3. **Modular Stadium Presets & Factory:**
   - [`standard_pitch.h`](viewer/simple/standard_pitch.h): `StandardPitchRenderer` ($100.0\text{ m} \times 100.0\text{ m}$, $8\text{ px/m}$, grass turf, center circle & spot).
   - [`fifa.h`](viewer/simple/fifa.h): `FifaPitchRenderer` ($105.0\text{ m} \times 68.0\text{ m}$, $10\text{ px/m}$, alternating mown lawn stripes, 18-yard penalty areas, 6-yard goal areas, penalty spots/arcs, corner arcs, goal nets).
   - [`nba.h`](viewer/simple/nba.h): `NbaCourtRenderer` ($28.65\text{ m} \times 15.24\text{ m}$, $28\text{ px/m}$, two-tone Royal Blue `#184C9E` playing surface & Crimson Red `#B83038` apron/keys/center circle, dashed free-throw circles, key rebounding ticks, 3-point corner straights, restricted arcs, backboard/rim assemblies).
   - [`stadium_preset.h`](viewer/simple/stadium_preset.h): Preset resolver factory `CreatePitchRendererFromFlag(flag)`.
4. **Palette & Tracking State ([`viewer/simple/simple_sensor_track.h`](viewer/simple/simple_sensor_track.h)):**
   Provides high-contrast sensor color mapping (`Palette::GetSensorColor`) and historical state management (`SimpleSensorTrack`) with rolling 25-point breadcrumb trails and instantaneous speed calculation.
5. **Layered Pitch Renderer ([`viewer/simple/simple_pitch_renderer.h`](viewer/simple/simple_pitch_renderer.h)):**
   Coordinates multi-layer rendering: delegating surface/line drawing to `IPitchRenderer`, fading alpha motion trails (`SimplePitchRenderer::DrawTrails`), athlete discs with drop shadows and speed tags (`SimplePitchRenderer::DrawPlayers`), header/footer HUD (`SimplePitchRenderer::DrawHud`), and full composite rendering (`SimplePitchRenderer::Render`).
6. **Viewer Orchestration Engine ([`viewer/simple/simple_viewer_engine.h`](viewer/simple/simple_viewer_engine.h)):**
   Encapsulates ZeroMQ ingestion via the shared `kinexon_zmq` library (`ZmqSubscriber`), non-blocking packet draining (`Step()`), pluggable `std::unique_ptr<IPitchRenderer>` management, frame rendering (`Render()`), and atomic lifecycle management (`Stop()`, `IsRunning()`). Symmetrically supports interactive ~60 FPS GUI display (`RunInteractive()`) and headless CI snapshot generation (`RunSnapshot()`).

### 5.2 Ultra-Lean Main Entry Point ([`viewer/simple/main.cpp`](viewer/simple/main.cpp))
With engine and signal hooks encapsulated, `main.cpp` is an ultra-lean 10-line entry point delegating to `SimpleViewerEngine`:
```cpp
#include "simple_viewer_engine.h"

int main(int argc, char* argv[]) {
  auto config = kinexon::simple_viewer::ParseSimpleViewerCommandLine(argc, argv);
  kinexon::simple_viewer::SimpleViewerEngine viewer(config);
  return viewer.Run();
}
```

### 5.3 Pluggable Strategy Architecture (`IPitchRenderer`)
The viewer eliminates hardcoded pitch geometry by abstracting athletic surfaces behind the `IPitchRenderer` interface:

```cpp
class IPitchRenderer {
 public:
  virtual ~IPitchRenderer() = default;
  [[nodiscard]] virtual std::string Name() const = 0;
  [[nodiscard]] virtual std::string CliFlag() const = 0;
  [[nodiscard]] virtual float DefaultLengthM() const = 0;
  [[nodiscard]] virtual float DefaultWidthM() const = 0;
  [[nodiscard]] virtual float DefaultScalePxPerM() const = 0;
  [[nodiscard]] virtual cv::Scalar BackgroundColor() const = 0;
  virtual void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) const = 0;
};
```

`SimpleViewerEngine` holds a `std::unique_ptr<IPitchRenderer>` initialized via `CreatePitchRendererFromFlag(config.stadium_flag)`. Custom renderers can be injected at runtime via constructor dependency injection or `SetPitchRenderer()`.

### 5.4 Metric Coordinate Geometry via `PitchPainter`
Rather than calculating pixel offsets manually, stadium implementations use `PitchPainter`, which accepts dimensions directly in meters:

```cpp
PitchPainter painter(canvas, config);
painter.DrawLineM(x1, y1, x2, y2, color, thickness);       // Metric line segment
painter.DrawRectM(x1, y1, x2, y2, color, thickness);       // Hollow metric rectangle
painter.DrawFilledRectM(x1, y1, x2, y2, color);            // Filled metric rectangle
painter.DrawCircleM(cx, cy, radius_m, color, thickness);   // Metric circle
painter.DrawSpotM(cx, cy, color, radius_px);               // Circular spot
painter.DrawArcM(cx, cy, radius_m, start_deg, end_deg);    // Elliptical arc
```

### 5.5 Step-by-Step Developer Guide: Adding a New Stadium
To add a new stadium or court type (e.g. Ice Hockey, Tennis, Handball):

1. **Implement `IPitchRenderer`**: Create `viewer/simple/<stadium>.h` defining dimensions, recommended scale, and drawing logic using `PitchPainter`.
2. **Register in Factory**: In `viewer/simple/stadium_preset.h`, add an entry to `StadiumType` and match the CLI flag in `CreatePitchRendererFromFlag()`.
3. **Add View Configuration Helper**: In `viewer/simple/simple_view_config.h`, add `Set<Stadium>()` setting length, width, scale, and stadium metadata, then add the flag to `ParseSimpleViewerCommandLine()`.
4. **Update Runner Scripts**: In `run.sh` and `run.ps1`, add the CLI flag case translating the preset to `--length <L> --width <W>` for the generator and passing the flag to the viewer.

### 5.6 Metric Breadcrumb Trail History & Velocity Tags
`SimpleSensorTrack` is an encapsulated domain class maintaining a rolling buffer of 25 previous metric coordinates per sensor:
```cpp
class SimpleSensorTrack {
 public:
  SimpleSensorTrack() = default;
  explicit SimpleSensorTrack(uint64_t sensor_id);

  void Update(const Position& msg);
  void ClearTrail();

  uint64_t SensorId() const;
  float X() const; float Y() const; float Z() const;
  uint64_t TimestampMs() const;
  double Speed() const;
  const cv::Scalar& Color() const;
  const std::deque<cv::Point2f>& Trail() const;
};
```
Fading alpha lines connect consecutive history coordinates to visualize agent velocity headings (projected dynamically to screen pixels via `config.ToScreen(...)`), while player discs feature black drop shadows, center core dots, and instantaneous velocity annotations ($\text{m/s}$).

### 5.7 Directional Velocity Orientation Chevrons (Athlete Heading Arrows)
To provide immediate visual perception of athlete momentum and directional orientation, `SimplePitchRenderer::DrawPlayers` renders high-contrast directional chevrons on all moving athletes:
1. **Mathematical Heading Derivation**:
   In `SimpleSensorTrack::Update`, the planar heading angle is derived from consecutive position fixes:
   $$\theta = \text{atan2}(\Delta y, \, \Delta x)$$
   When positional displacement is negligible ($\Delta d \le 0.005\text{ m}$), the track retains its previously computed heading to prevent noise-induced orientation flips.
2. **Screen-Space Inversion**:
   Because OpenCV canvas coordinates place $(0, 0)$ at the top-left with inverted vertical axes ($\Delta y_{\text{screen}} = -\Delta y_{\text{pitch}}$), the screen orientation angle is mapped as:
   $$\phi_{\text{screen}} = -\theta$$
   Unit orientation vectors are then computed as:
   $$u_x = \cos(\phi_{\text{screen}}), \qquad u_y = \sin(\phi_{\text{screen}})$$
3. **Chevron Geometry**:
   The directional indicator is constructed as an isosceles triangle polygon with a forward tip extending to radius $R_{\text{tip}} = 19\text{ px}$ and base wings seated at radius $R_{\text{inner}} = 11\text{ px}$ with lateral spread $\pm 6\text{ px}$:
   $$\mathbf{p}_{\text{tip}} = \mathbf{p}_{\text{center}} + \begin{pmatrix} 19 u_x \\ 19 u_y \end{pmatrix}, \quad \mathbf{p}_{\text{left}} = \mathbf{p}_{\text{center}} + \begin{pmatrix} 11 u_x - 6 u_y \\ 11 u_y + 6 u_x \end{pmatrix}, \quad \mathbf{p}_{\text{right}} = \mathbf{p}_{\text{center}} + \begin{pmatrix} 11 u_x + 6 u_y \\ 11 u_y - 6 u_x \end{pmatrix}$$
4. **Drop Shadows & Outline**:
   A black offset drop shadow is rasterized at $\mathbf{p} + (1, 1)$, followed by a solid white filled polygon (`#FFFFFF`) and a dark anti-aliased perimeter polyline (`#1E1E1E`), providing sharp contrast against any playing surface (grass lawns, red aprons, blue courts).
5. **Noise Gating**:
   When an athlete's speed falls below $0.2\text{ m/s}$, the chevron is omitted to prevent visual jitter caused by stationary sensor measurement noise ($\pm 30\text{ cm}$).
6. **Runtime Toggle**:
   Chevron rendering can be toggled on/off dynamically via the `<kbd>C</kbd>` hotkey without disrupting telemetry ingestion or motion trails.

### 5.8 Interactive Runtime Controls & Hotkey Dispatch
In interactive GUI mode (`RunInteractive`), `SimpleViewerEngine::ProcessKey` samples keyboard events on every tick (via `cv::waitKeyEx(16)`), providing real-time controls without restarting the visualizer. Full key codes are decoded by `InputController::Translate`, which strips GTK modifier bits and ignores extended keys (arrows, F-keys) so they cannot alias ASCII shortcuts (e.g. Left `0xFF51` → `'Q'`):

| Key | Action | Implementation & Behavior |
| :--- | :--- | :--- |
| <kbd>Space</kbd> | **Pause / Resume** | Toggles `paused_`. Suspends telemetry ingestion while keeping the visual state frozen; displays an amber `[PAUSED]` badge in the top header. |
| <kbd>C</kbd> / <kbd>c</kbd> | **Toggle Chevrons** | Toggles `show_chevrons_`. Dynamically enables or hides directional velocity chevrons on athletes. Footer updates to `Chevrons (ON/OFF)`. |
| <kbd>T</kbd> / <kbd>t</kbd> | **Toggle Trails** | Toggles `show_trails_`. Dynamically enables or hides historical motion trails. Footer updates to `Trails (ON/OFF)`. |
| <kbd>1</kbd> / <kbd>P</kbd> / <kbd>B</kbd> | **Standard Pitch** | Invokes `SwitchPitch(StadiumType::kStandard)`, switching canvas to 100×100m. Supports ASCII `'1'`, keypad/numpad 1, AZERTY `&`, and letter shortcuts `P` / `B`. |
| <kbd>2</kbd> / <kbd>F</kbd> | **FIFA Pitch** | Invokes `SwitchPitch(StadiumType::kFifa)`, switching canvas to 105×68m. Supports ASCII `'2'`, keypad/numpad 2, AZERTY `é`, and letter shortcut `F`. |
| <kbd>3</kbd> / <kbd>N</kbd> | **NBA Court** | Invokes `SwitchPitch(StadiumType::kNba)`, switching canvas to 28.65×15.24m. Supports ASCII `'3'`, keypad/numpad 3, AZERTY `"`, and letter shortcut `N`. |
| <kbd>S</kbd> / <kbd>s</kbd> | **Interactive Snapshot** | Captures the current off-screen frame to disk (`snapshot_<timestamp>.png` or configured path) without interrupting playback. |
| <kbd>Q</kbd> / <kbd>Esc</kbd> | **Clean Exit** | Sets `running_ = false`, signals termination, and destroys OpenCV windows cleanly. |

#### Dynamic Pitch Switching & Window Reallocation:
When `SwitchPitch()` is called, `config_` updates its metric dimensions and pixel scaling, and `pitch_renderer_` is reassigned to the new preset. In the main interactive loop:
```cpp
if (frame.rows != config_.canvas_height_px || frame.cols != config_.canvas_width_px) {
  frame = CreateCanvas();
  cv::resizeWindow(window_name, config_.canvas_width_px, config_.canvas_height_px);
  cv::setWindowTitle(window_name, config_.window_title);
}
```
This automatically reallocates the frame buffer and resizes the native GUI window smoothly at runtime.

### 5.9 Uncluttered Multi-Layer HUD Architecture
To prevent text collisions across differing canvas aspect ratios and narrow courts (such as the NBA court at 902px width), the Heads-Up Display (`SimplePitchRenderer::DrawHud`) is separated into dedicated header and footer zones:
* **Top Header Banner ($y = 22\text{ px}$)**:
  Displays the viewer title, active stadium name, tracked sensor count, and optional `[PAUSED]` alert in amber:
  ```text
  Kinexon Simple LPS Viewer | NBA Basketball Court (28.65x15.24m) | Active: 10 Sensors [PAUSED]
  ```
* **Bottom Footer Legend ($y = H - 16\text{ px}$)**:
  Dedicated to runtime hotkey shortcuts and real-time toggle states:
  ```text
  Hotkeys: [Space] Pause | [C] Chevrons (ON) | [T] Trails (ON) | [1/P] Std [2/F] FIFA [3/N] NBA | [S] Snap | [Q] Quit
  ```
  Positioning keys exclusively in the footer completely prevents horizontal overlap on narrow canvas widths while keeping the top status bar clear and readable.

---

## 6. ZeroMQ Transport Protocol & Messaging Architecture (`lib/zmq`)

High-frequency telemetry distribution across the LPS pipeline is decoupled through a dedicated, header-only C++20 transport library located in [`lib/zmq/`](../lib/zmq/) ([Technical Specification](../lib/zmq/README.md)).

### 6.1 Brokerless Messaging vs. Traditional Message Brokers
Traditional enterprise messaging topologies (RabbitMQ, Kafka) route traffic through an intermediary broker daemon. In microsecond-critical sports analytics pipelines, this introduces severe drawbacks:
1. **Network Hop Overhead**: Each message incurs a double hop ($\text{Publisher} \to \text{Broker} \to \text{Subscriber}$), doubling network transit latency.
2. **Broker Serialization & Disk Bottlenecks**: Broker queues require acknowledgment handling, persistent transaction logging, and memory coordination.
3. **Operational Complexity**: Requires managing external service daemons, container orchestrators, and network routing configurations.

**ZeroMQ eliminates the broker entirely**:
- Sockets connect directly peer-to-peer over `tcp://` or Unix domain sockets (`ipc://`).
- Sockets handle background I/O asynchronously via a lightweight internal thread pool (`zmq::context_t`).
- Senders push directly into lock-free in-memory queues, achieving millions of messages per second with microsecond delivery latency.

### 6.2 Message-Oriented Framing
Standard BSD/TCP sockets operate on continuous raw byte streams where packet boundaries are undefined. Applications running over raw TCP must implement custom packet framing, delimiter scanning, or length-prefixed protocol headers.

ZeroMQ enforces **atomic discrete message boundaries** (`zmq::message_t`). Senders transmit a discrete frame of bytes, and receivers receive the exact, self-contained frame. This maps 1:1 with Protocol Buffers serialization.

### 6.3 ZeroMQ RAII Components in `kinexon_zmq`

#### 1. `kinexon::ZmqPublisher` ([`lib/zmq/zmq_publisher.h`](../lib/zmq/zmq_publisher.h))
- **Dedicated I/O Context**: Owns `zmq::context_t ctx_(1)` managing one dedicated background I/O thread.
- **High-Water Mark (`sndhwm = 1000`)**: Caps egress queue memory. When a slow consumer lags, ZeroMQ drops the oldest telemetry messages. This is a critical design choice for real-time LPS: **current liveliness takes strict precedence over historical buffering**.
- **Zero Linger (`linger = 0`)**: On process termination, unsent packets in the queue are immediately discarded. This releases bound ports immediately, completely preventing `EADDRINUSE` port collision when restarting processes quickly.
- **Direct Wire Serialization**:
  ```cpp
  template <typename ProtoMessage>
  void Send(const ProtoMessage& msg) {
    zmq::message_t zmsg(msg.ByteSizeLong());
    msg.SerializeToArray(zmsg.data(), static_cast<int>(zmsg.size()));
    pub_.send(zmsg, zmq::send_flags::none);
  }
  ```
  Pre-computes exact serialized wire size via `msg.ByteSizeLong()` and serializes bytes directly into the ZeroMQ frame buffer with zero intermediate heap copies.

#### 2. `kinexon::ZmqSubscriber` ([`lib/zmq/zmq_subscriber.h`](../lib/zmq/zmq_subscriber.h))
- **Promiscuous Subscription**: Automatically sets `sockopt::subscribe = ""` upon connection to ingest all telemetry messages without topic prefix filtering.
- **Zero Linger (`linger = 0`)**: Immediate socket teardown on scope exit.
- **Signal Interrupt Recovery (`EINTR`)**: Catches `zmq::error_t` and checks `e.num() == EINTR`. If the process receives a `SIGINT` (`Ctrl+C`), it returns `false` gracefully rather than terminating with an unhandled exception.
- **Non-Blocking Polling**: Supports `zmq::recv_flags::dontwait`, enabling GUI render loops to drain available packets without stalling frame rates.
- **Wire Payload Validation**: Deserializes via `msg.ParseFromArray(...)`, verifying message structure and rejecting truncated or corrupted payloads.

---

## 7. Verification & 100% Test Coverage

All components across the repository are rigorously tested with **100% line coverage** verified by GCC 13 and `gcovr` across all 24 source and test files (**2,877 / 2,877 lines executed**, 0 missing lines):

```text
------------------------------------------------------------------------------
                           GCC Code Coverage Report
Directory: .
------------------------------------------------------------------------------
File                                       Lines     Exec  Cover   Missing
------------------------------------------------------------------------------
generator/simple/main.cpp                     11       11   100%
generator/simple/simple_engine.h              89       89   100%
generator/simple/simple_player.h              75       75   100%
generator/simple/tests/simple_test.cpp       342      342   100%
lib/util/scoped_engine_run.h                  68       68   100%
lib/util/tests/util_test.cpp                  61       61   100%
lib/zmq/tests/zmq_test.cpp                   138      138   100%
lib/zmq/zmq_publisher.h                       12       12   100%
lib/zmq/zmq_subscriber.h                      19       19   100%
subscriber/main.cpp                           20       20   100%
subscriber/sensor_state.h                     27       27   100%
subscriber/subscriber_engine.h                22       22   100%
subscriber/tests/subscriber_test.cpp         258      258   100%
viewer/simple/fifa.h                          50       50   100%
viewer/simple/main.cpp                        12       12   100%
viewer/simple/nba.h                           79       79   100%
viewer/simple/pitch_renderer.h                26       26   100%
viewer/simple/simple_pitch_renderer.h         85       85   100%
viewer/simple/simple_sensor_track.h           53       53   100%
viewer/simple/simple_view_config.h           103      103   100%
viewer/simple/simple_viewer_engine.h         165      165   100%
viewer/simple/stadium_preset.h                14       14   100%
viewer/simple/standard_pitch.h                16       16   100%
viewer/simple/tests/simple_viewer_test.cpp  1132     1132   100%
------------------------------------------------------------------------------
TOTAL                                       2877     2877   100%
------------------------------------------------------------------------------
```

All 13 CTest test suites pass 100%:
- **`SimpleTests` (8 tests):** Velocity clamping under extreme acceleration, elastic boundary reflection, pitch boundary enforcement, noise envelope bounds, Protocol Buffers wire serialization, default athlete pool initialization, ZeroMQ publisher transport, and asynchronous engine lifecycle stop via `ScopedEngineRun`.
- **`SubscriberTests` (9 tests):** Serialization roundtrip, corrupted payload rejection, initial tick zero-speed baseline, multi-tick velocity accuracy, Protobuf overload speed computation, multi-sensor tracking independence, live ZeroMQ stream reception, subscriber single-tick dispatch, and asynchronous engine lifecycle stop via `ScopedEngineRun`.
- **`SimpleViewerTests` (30+ tests):** CLI parsing options, metric coordinate projection math, 16-color palette wrapping, velocity orientation chevrons (heading angle derivation, screen coordinate projection, noise gating at $<0.2\text{ m/s}$, runtime hotkey toggle), runtime interactive hotkeys (`Space`, `C`, `T`, `1-3`, `S`, `Q`/`Esc`), dynamic pitch switching with canvas reallocation and window resizing, multi-layer HUD with separate header/footer, ZeroMQ packet ingestion, headless snapshot generation, and lifecycle management.
- **`ZmqTests` (8 tests in `lib/zmq/tests/zmq_test.cpp`):** ZeroMQ publisher socket options (`sndhwm == 1000`, `linger == 0`), zero-copy message sending, subscriber options, non-blocking empty queue draining (`recv_flags::dontwait`), corrupted non-protobuf payload rejection, end-to-end publish/subscribe Protobuf roundtrip, high-frequency multi-message streaming in order, and zero-linger immediate socket rebinding without collision.
- **`UtilTests` (4 tests in [`lib/util/tests/util_test.cpp`](../lib/util/tests/util_test.cpp)):** [`ScopedEngineRun`](../lib/util/README.md) RAII atomic flag enter/exit management, previous signal handler restoration on scope exit, `SIGINT` signal interception and engine stop, and exception safety state restoration during stack unwinding.
- **CLI Validation Tests (8 tests):** Validates `--help` menus and invalid argument handling across all binaries (`simple`, `subscriber`, `simple_viewer`).

For technical capabilities identified for future architectural phases (including Helbing Social Force inter-agent collision avoidance, Hookean boundary steering, goalkeeper penalty box spatial confinement, biomechanical running gait vertical oscillation, multi-threaded MPSC concurrency, and digital low-pass velocity filtering), see the [Future Roadmap & Out-of-Scope Features](../README.md#future-roadmap--out-of-scope-features) chapter in the main repository [`README.md`](../README.md).
