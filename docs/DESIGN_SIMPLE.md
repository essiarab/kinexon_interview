# System Design: Simple LPS Tracking Pipeline

**A streamlined reference for the Simple Generator, Telemetry Subscriber, and Baseline Pitch Viewer.**

---

## 1. High-Level Pipeline Architecture

The baseline LPS simulation pipeline consists of three lightweight, decoupled components communicating over ZeroMQ PUB/SUB sockets (the generator binds `tcp://*:5556`; clients connect to `tcp://localhost:5556` by default):

<p align="center">
  <img src="images/simple_architecture_diagram.svg" alt="Simple LPS Tracking Pipeline Architecture" width="100%" style="max-width:940px; border-radius:10px; box-shadow:0 8px 24px rgba(0,0,0,0.3);" />
</p>

1. **Simple Generator (`simple`):** Single-threaded, zero-allocation generator modeling independent athletes on a rectangular field. Defaults: 10 athletes, 10 Hz, $100\text{ m} \times 100\text{ m}$; all configurable via `--players`, `--rate`, `--length`, and `--width`.
2. **Telemetry Subscriber (`subscriber`):** Headless stream auditor deserializing Protocol Buffers packets in-place and deriving instantaneous velocity vectors with $O(1)$ single-pass hash lookups.
3. **Simple Pitch Viewer (`simple_viewer`):** Lightweight OpenCV 2D visualizer rendering athlete positions, heading chevrons, historical breadcrumb trails, and real-time telemetry metrics on standard, FIFA, NBA, or custom-sized fields.

---

## 2. 30-Second Steady-State Baseline Simulation

The simple simulation was executed continuously for 30 full seconds, capturing steady-state agent wandering, velocity clamping, and boundary interactions:

<p align="center">
  <img src="images/architecture_simple_30s.png" alt="Simple Generator 30-Second Steady-State Simulation" width="100%" style="max-width:850px; border-radius:8px; box-shadow:0 4px 16px rgba(0,0,0,0.25);" />
</p>

### Key Characteristics after 30 Seconds:
- **Pitch Dimensions:** Standard square pitch ($100.0\text{ m} \times 100.0\text{ m}$) at $8.0\text{ px/m}$ resolution ($900\times 900\text{ px}$ canvas).
- **Unconstrained Random Walk:** All 10 athletes roam the entire pitch independently.
- **Velocity Clamping:** True athlete speeds are strictly bounded below biological sprint limits ($v_{\max} = 8.5\text{ m/s} \approx 30.6\text{ km/h}$). The speed labels are raw per-tick estimates from two consecutive noisy fixes ($\pm 30\text{ cm}$), so individual readings can exceed the cap (see §3.3.4).
- **Historical Breadcrumb Trails:** 25-step fading motion trails depict continuous trajectory curvature.
- **Heading Chevrons:** White arrows show each athlete's instantaneous heading (hidden below $0.2\text{ m/s}$).
- **Compact Wire Payload:** Transmits pure `Position` coordinates, minimizing network payload footprint.

### Stadium Preset Examples
The same 30-second run with the generator configured to matching dimensions (`--length 105 --width 68` and `--length 28.65 --width 15.24`) and the viewer started with `--fifa` or `--nba`:

<p align="center">
  <img src="images/stadium_fifa.png" alt="FIFA 105x68m regulation pitch after a 30-second run" width="100%" style="max-width:850px;" />
</p>

- **FIFA Regulation Pitch:** $105\text{ m} \times 68\text{ m}$ at $10\text{ px/m}$ ($1150 \times 780\text{ px}$ canvas) with mown stripes, penalty and goal areas, penalty arcs, corner arcs, and goal nets.

<p align="center">
  <img src="images/stadium_nba.png" alt="NBA 28.65x15.24m basketball court after a 30-second run" width="100%" style="max-width:850px;" />
</p>

- **NBA Basketball Court:** $28.65\text{ m} \times 15.24\text{ m}$ at $28\text{ px/m}$ ($902 \times 527\text{ px}$ canvas) with the two-tone floor, painted keys, free-throw circles, three-point arcs, and baskets. Because athletes keep soccer-like speeds, their 25-point trails span a large part of the small court.

---

## 3. Simple Generator Architecture (`simple`)

The simple generator ([`generator/simple/main.cpp`](../generator/simple/main.cpp)) is engineered for deterministic microsecond execution: players are allocated once at startup and the tick loop performs no heap allocations. It is structured across modular components:

### 3.1 Modular Component Architecture
1. **Athlete Entity ([`generator/simple/simple_player.h`](../generator/simple/simple_player.h)):**
   `SimplePlayer` keeps position and velocity private behind const accessors. `Step(dt, rng)` advances the motion model (§3.3) and `ToProto(out, ts_ms, rng)` writes a noisy `Position`. Random draws use the caller's `std::mt19937`, so there is no shared static state.
2. **Transport:** the engine publishes through `ZmqPublisher` from the shared `kinexon_zmq` library (§6).
3. **Simulation Engine Runner ([`generator/simple/simple_engine.h`](../generator/simple/simple_engine.h)):**
   `SimpleEngine` lays out athletes on a grid inside the field (`CreateCustomPlayers()`), runs a drift-free fixed-rate loop (`std::this_thread::sleep_until`), and stops cleanly via `Stop()` or a signal. It is built from a `SimpleGeneratorConfig` or from explicit endpoint, player count, rate, and field size.
4. **CLI Configuration ([`generator/simple/simple_generator_config.h`](../generator/simple/simple_generator_config.h)):**
   `SimpleGeneratorConfig::FromCommandLine` parses `-e/--endpoint`, `-n/--players` (1–10000), `-r/--rate` (1–1000 Hz), and `-l/--length` / `-w/--width` (positive meters). Numbers are parsed strictly (the whole argument must be a valid number in range); invalid input sets an error instead of throwing. Sport flags such as `--fifa` are rejected like any unknown option: the generator only takes metric dimensions, and `run.sh` translates sport flags into them. The config setters store values as given; for values set programmatically (bypassing the parser), `SimpleEngine`'s constructor is the single safety net and replaces a non-positive rate or field size with the defaults.

### 3.2 Entry Point ([`generator/simple/main.cpp`](../generator/simple/main.cpp))
`main()` parses the command line, prints usage for `--help` (exit `0`) or a parse error (exit `1`), and otherwise runs `SimpleEngine`. Transport errors such as a port already in use are caught and reported with exit code `1` instead of an abort.

### 3.3 Kinematics, Velocity Momentum & Measurement Noise
Each athlete state $(x, y, v_x, v_y)$ is integrated on every tick (default $f = 10\text{ Hz}$, $\Delta t = 100\text{ ms}$) through a 4-stage numerical pipeline in [`generator/simple/simple_player.h`](../generator/simple/simple_player.h):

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

#### 3.3.2 Speed Clamping
Speed is capped at human sprint pace ($v_{\max} = 8.5\text{ m/s} \approx 30.6\text{ km/h}$) by scaling the whole velocity vector:

$$\mathbf{v} \leftarrow \begin{cases} \mathbf{v} \cdot \dfrac{v_{\max}}{\|\mathbf{v}\|_2} & \text{if } \|\mathbf{v}\|_2 > v_{\max} \ \mathbf{v} & \text{otherwise} \end{cases}, \qquad \|\mathbf{v}\|_2 = \sqrt{v_x^2 + v_y^2}$$

Scaling both components by the same factor keeps the running direction, and the limit is the same in every direction. Clamping $v_x$ and $v_y$ separately would do neither: a diagonal runner at $(8.5, 8.5)$ would reach $12.02\text{ m/s}$, and clamping only one component bends the heading. [`SimplePlayer::Step`](../generator/simple/simple_player.h) compares $v_x^2 + v_y^2$ with $v_{\max}^2$ and takes the square root only when the cap applies.

#### 3.3.3 Position Integration & Elastic Boundary Reflection
The position is integrated along the updated velocity vector, bounded by the field length $L$ and width $W$ (default $L = W = 100\text{ m}$):

$$x(t + \Delta t) = \text{clamp}(x(t) + v_x(t + \Delta t) \Delta t, \, 0, \, L)$$
$$y(t + \Delta t) = \text{clamp}(y(t) + v_y(t + \Delta t) \Delta t, \, 0, \, W)$$

When an athlete reaches the field boundary ($x \le 0 \lor x \ge L$ or $y \le 0 \lor y \ge W$), an elastic collision inverts the normal velocity component:

$$\begin{cases} v_x \leftarrow -|v_x| & \text{if } x \ge L \\ v_x \leftarrow +|v_x| & \text{if } x \le 0 \end{cases}, \qquad \begin{cases} v_y \leftarrow -|v_y| & \text{if } y \ge W \\ v_y \leftarrow +|v_y| & \text{if } y \le 0 \end{cases}$$

#### 3.3.4 Spatial Telemetry Measurement Noise Jitter
To faithfully replicate radio-frequency tracking inaccuracies (such as UWB multipath and tag antenna orientation jitter), spatial noise is injected during Protocol Buffers serialization in `SimplePlayer::ToProto`:

$$\tilde{x} = \text{clamp}(x + \delta_x, \, 0, \, L), \quad \delta_x \sim \mathcal{U}(-\epsilon, +\epsilon)$$
$$\tilde{y} = \text{clamp}(y + \delta_y, \, 0, \, W), \quad \delta_y \sim \mathcal{U}(-\epsilon, +\epsilon)$$
$$\tilde{z} = \max(0, \, z + \delta_z), \quad \delta_z \sim \mathcal{U}(-\epsilon, +\epsilon)$$

* **Jitter Envelope**: $\epsilon = 0.30\text{ m}$ ($\pm 30\text{ cm}$).
* **Boundary Invariant**: Clamping guarantees coordinates in transmitted packets never breach pitch lines.
* **Separation of Physical State and Sensor Jitter**: `ToProto` is a `const` member function. The ground-truth coordinates (`x_`, `y_`, `z_`) remain mathematically pure, preventing measurement noise from accumulating or corrupting physical integration across subsequent time steps.
* **Consequence for Derived Speed**: Consumers derive speed from two consecutive noisy fixes $\Delta t = 0.1\text{ s}$ apart. Each position difference carries up to $\pm 2\epsilon = \pm 0.6\text{ m}$ of noise per axis, so a stationary athlete shows a median apparent speed of about $3\text{ m/s}$. Smoothing (see the roadmap in the main README) is the planned remedy.

---

## 4. Subscriber Architecture (`subscriber`)

The telemetry subscriber ([`subscriber/main.cpp`](../subscriber/main.cpp)) provides low-latency console monitoring with zero dynamic allocations in the hot path.

### 4.1 Components
- **[`subscriber/sensor_state.h`](../subscriber/sensor_state.h):** `SensorState` keeps each sensor's last timestamp and position; `Update()` returns the speed since the previous fix.
- **Transport:** `ZmqSubscriber` from the shared `kinexon_zmq` library (§6).
- **[`subscriber/subscriber_engine.h`](../subscriber/subscriber_engine.h):** `SubscriberEngine` receives with a 250 ms timeout so it stays responsive to `Stop()` and signals, and passes each packet to a replaceable `TelemetryHandler` callback.

### 4.2 Single-Pass State Tracking & Velocity Calculation
To derive speed across ticks, the subscriber stores the previous fix in an `std::unordered_map<uint64_t, SensorState>` via direct bucket access:
```cpp
const double speed = history_[msg.sensorid()].Update(msg);
```
- **Single Hash Computation:** Resolves the bucket index exactly once per packet.
- **Robust Monotonicity Guard:** `if (last_ts > 0 && ts > last_ts)` prevents division-by-zero or negative time deltas if packets arrive out of sequence.
- **Double-Precision Distance:** Position deltas are widened to `double` before computing $\sqrt{\Delta x^2 + \Delta y^2}$.

### 4.3 Entry Point ([`subscriber/main.cpp`](../subscriber/main.cpp))
Parses `-h/--help` and `-e/--endpoint <url>` (or a positional endpoint, for backwards compatibility), rejects unknown options, and runs `SubscriberEngine`. Transport errors such as an unsupported endpoint are reported with exit code `1`.

### 4.4 Formatted Output
Prints real-time aligned console telemetry via `std::format` (`PrintTelemetry` in `sensor_state.h`):
```text
Sensor 01 | t=15200ms | pos: ( 45.21,  32.10, 1.50)m | speed: 4.82 m/s
Sensor 02 | t=15200ms | pos: ( 88.14,  14.20, 1.52)m | speed: 2.15 m/s
```

---

## 5. Simple Viewer Architecture (`simple_viewer`)

The dedicated minimalist viewer ([`viewer/simple/main.cpp`](../viewer/simple/main.cpp)) consumes the ZeroMQ stream and renders real-time tracking with zero dynamic reflection overhead, decomposed into modular components:

### 5.1 Modular Component Architecture
1. **Pitch Display & Coordinate Projection ([`viewer/simple/simple_view_config.h`](../viewer/simple/simple_view_config.h)):**
   Defines the built-in stadiums once, as `StadiumPreset` entries (`kStandardPreset`, `kFifaPreset`, `kNbaPreset`: flag, name, dimensions, pixel scale), and encapsulates display geometry, canvas resolution, preset application (`ApplyPreset()`, `SetFifa()`, `SetNba()`, `SetStandard()`), dimension-based preset detection (`SetDimensions()` / `ClassifyStadium()`, which match against the preset table, so e.g. 105x68 m is recognized as FIFA), and metric-to-screen coordinate mapping (`ToScreen()`, `ToPixels()`, `PitchRectPx()`).
   Command-line parsing lives in [`command_line_parser.h`](../viewer/simple/command_line_parser.h) (`CommandLineParser::Parse`): options are applied left to right, numbers are parsed strictly, and unknown options or missing values set an error.
2. **Pluggable Pitch Strategy & Metric Painter ([`viewer/simple/pitch_renderer.h`](../viewer/simple/pitch_renderer.h)):**
   Defines the abstract strategy interface `IPitchRenderer` decoupling pitch rendering from visualizer orchestration, and the `PitchPainter` geometry toolkit mapping real-world metric drawing primitives (`DrawLineM`, `DrawRectM`, `DrawFilledRectM`, `DrawCircleM`, `DrawSpotM`, `DrawArcM`) directly into canvas pixel space.
3. **Modular Stadium Presets & Factory:**
   - [`standard_pitch.h`](../viewer/simple/standard_pitch.h): `StandardPitchRenderer` ($100.0\text{ m} \times 100.0\text{ m}$, $8\text{ px/m}$, grass turf, center circle & spot).
   - [`fifa.h`](../viewer/simple/fifa.h): `FifaPitchRenderer` ($105.0\text{ m} \times 68.0\text{ m}$, $10\text{ px/m}$, alternating mown lawn stripes, 18-yard penalty areas, 6-yard goal areas, penalty spots/arcs, corner arcs, goal nets).
   - [`nba.h`](../viewer/simple/nba.h): `NbaCourtRenderer` ($28.65\text{ m} \times 15.24\text{ m}$, $28\text{ px/m}$, two-tone Royal Blue `#184C9E` playing surface & Crimson Red `#B83038` apron/keys/center circle, dashed free-throw circles, key rebounding ticks, 3-point corner straights, restricted arcs, backboard/rim assemblies).
   - [`stadium_preset.h`](../viewer/simple/stadium_preset.h): Preset resolver factory `CreatePitchRendererFromFlag(flag)`.
4. **Palette & Tracking State ([`viewer/simple/simple_sensor_track.h`](../viewer/simple/simple_sensor_track.h), [`track_manager.h`](../viewer/simple/track_manager.h)):**
   Provides high-contrast sensor color mapping (`Palette::GetSensorColor`) and historical state management (`SimpleSensorTrack`) with rolling 25-point breadcrumb trails, instantaneous speed, and heading. `TrackManager` owns all tracks behind a mutex and drains queued packets in batches (`Drain()`).
5. **Layered Renderers:**
   [`scene_renderer.h`](../viewer/simple/scene_renderer.h) (`SceneRenderer`) composes each frame: pitch surface via `IPitchRenderer`, then trails and athletes via [`player_renderer.h`](../viewer/simple/player_renderer.h) (`PlayerRenderer`: discs, chevrons, speed labels, fading trails), then the header/footer HUD via [`hud_renderer.h`](../viewer/simple/hud_renderer.h) (`HudRenderer`).
6. **Input, Window & Snapshots:**
   [`input_controller.h`](../viewer/simple/input_controller.h) (`InputController::Translate`) decodes full key codes into `ViewerAction`s; [`viewer_window.h`](../viewer/simple/viewer_window.h) (`ViewerWindow`) owns the HighGUI window and frame buffer; [`snapshot_runner.h`](../viewer/simple/snapshot_runner.h) (`SnapshotRunner`, `WriteSnapshotImage`) runs headless capture and reports image-write failures instead of throwing.
7. **Viewer Orchestration Engine ([`viewer/simple/simple_viewer_engine.h`](../viewer/simple/simple_viewer_engine.h)):**
   Encapsulates ZeroMQ ingestion via the shared `kinexon_zmq` library (`ZmqSubscriber`), non-blocking packet draining (`Step()`), pluggable `std::unique_ptr<IPitchRenderer>` management, frame rendering (`Render()`), and atomic lifecycle management (`Stop()`, `IsRunning()`). Symmetrically supports interactive ~60 FPS GUI display (`RunInteractive()`) and headless CI snapshot generation (`RunSnapshot()`).

### 5.2 Entry Point ([`viewer/simple/main.cpp`](../viewer/simple/main.cpp))
`main()` handles `--help` and parse errors, then runs `SimpleViewerEngine`. Fatal exceptions, such as a malformed endpoint or a missing display, are reported with exit code `1`.

### 5.3 Pluggable Strategy Architecture (`IPitchRenderer`)
The viewer eliminates hardcoded pitch geometry by abstracting athletic surfaces behind the `IPitchRenderer` interface:

```cpp
class IPitchRenderer {
 public:
  virtual ~IPitchRenderer() = default;
  [[nodiscard]] virtual const StadiumPreset& Preset() const = 0;  // flag, name, size, scale
  [[nodiscard]] virtual cv::Scalar BackgroundColor() const = 0;
  virtual void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) const = 0;
};
```

Each renderer returns its entry from the preset table, so a stadium's name, flag, dimensions, and scale are defined in exactly one place.

`SimpleViewerEngine` holds a `std::unique_ptr<IPitchRenderer>` initialized via `CreatePitchRendererFromFlag(config.StadiumFlag())`. Custom renderers can be injected at runtime via constructor dependency injection or `SetPitchRenderer()`.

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
painter.DrawDashedArcM(cx, cy, radius_m, start_deg, end_deg, step_deg, dash_deg);  // Dashed arc
```

### 5.5 Step-by-Step Developer Guide: Adding a New Stadium
To add a new stadium or court type (e.g. Tennis, Ice Hockey, Handball):

1. **Define the preset** in `viewer/simple/simple_view_config.h` and append it to `kStadiumPresets`; dimension-based detection (`--length 23.77 --width 10.97` becoming "tennis") then works automatically:
   ```cpp
   inline constexpr StadiumPreset kTennisPreset{"--tennis", "Tennis Court (23.77x10.97m)", 23.77f,
                                                10.97f, 30.0f};
   ```
2. **Implement `IPitchRenderer`** in `viewer/simple/tennis.h`, drawing with `PitchPainter` in meters:
   ```cpp
   class TennisCourtRenderer final : public IPitchRenderer {
    public:
     [[nodiscard]] const StadiumPreset& Preset() const override { return kTennisPreset; }
     [[nodiscard]] cv::Scalar BackgroundColor() const override { return {40, 110, 50}; }
     void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) const override {
       canvas.setTo(BackgroundColor());
       PitchPainter painter(canvas, config);
       painter.DrawRectM(0.0f, 0.0f, config.FieldLengthM(), config.FieldWidthM());
       painter.DrawLineM(config.FieldLengthM() / 2.0f, 0.0f, config.FieldLengthM() / 2.0f,
                         config.FieldWidthM());  // net
     }
   };
   ```
3. **Register the flag**: add a case to `CreatePitchRendererFromFlag()` in `viewer/simple/stadium_preset.h`, and `--tennis` → `config.ApplyPreset(kTennisPreset)` in `CommandLineParser::Parse()` (unknown flags are rejected, so this is required). For a runtime hotkey, also add a `StadiumType` value, a case in `SimpleViewerEngine::SwitchPitch`, and a key in `InputController::Translate`.
4. **Update the runner**: in `run.sh`, translate `--tennis` to `--length 23.77 --width 10.97` for the generator and pass the flag to the viewer (and add a `-Tennis` switch to `run.ps1` if wanted).

New code must pass the CI clang-tidy job; the example above follows the enforced style.

### 5.6 Trails and Speed Labels
`SimpleSensorTrack` ([`simple_sensor_track.h`](../viewer/simple/simple_sensor_track.h)) keeps each sensor's latest position, speed, heading, and a rolling 25-point trail. `PlayerRenderer` draws the trail as fading lines, then the athlete disc with a drop shadow and a speed label in m/s.

### 5.7 Heading Chevrons
Each track derives its heading from consecutive fixes, $\theta = \text{atan2}(\Delta y, \Delta x)$, and keeps the previous heading when the athlete moved less than 5 mm, so noise cannot flip it. `PlayerRenderer::DrawPlayers` draws a white, outlined triangle pointing along the heading. The angle is negated because screen $y$ points down. Athletes slower than $0.2\text{ m/s}$ get no chevron, which hides noise-driven jitter from stationary sensors. <kbd>C</kbd> toggles chevrons at runtime.

### 5.8 Interactive Runtime Controls & Hotkey Dispatch
In interactive mode, `SimpleViewerEngine::ProcessKey` reads a key on every loop iteration (`cv::waitKeyEx(16)`); the keys are listed in the [README](../README.md#interactive-gui-controls--hotkeys). `InputController::Translate` strips GTK modifier bits and ignores extended keys (arrows, F-keys), so for example Left (`0xFF51`) cannot alias `'Q'`. Stadium keys also accept the keypad digits and the AZERTY characters `&`, `é`, `"`.

#### Switching Stadiums at Runtime
`SwitchPitch()` updates the config's dimensions and scale and swaps `pitch_renderer_` to match (`StadiumType::kCustom` restores the launch dimensions). On the next iteration `ViewerWindow::Synchronize` reallocates the frame buffer and resizes the window if the canvas size changed; the resize is skipped when no display is available.

All HighGUI calls (`Open`, `Show`, `WaitKey`) happen on the thread that calls `Run()`. With the Qt backend, window calls made from another thread block until the GUI thread handles them, so the engine must be driven from the main thread; other threads may only use the thread-safe controls (`Stop()`, `TogglePause()`, `SwitchPitch()`, ...). Tests follow the same rule; see `RunInteractiveWithController` in `simple_viewer_engine_test.cpp`.

### 5.9 Uncluttered Multi-Layer HUD Architecture
To prevent text collisions across differing canvas aspect ratios and narrow courts (such as the NBA court at 902px width), the Heads-Up Display (`HudRenderer::DrawHud`) is separated into dedicated translucent header and footer bars:
* **Top Header Bar ($y = 6$ to $34\text{ px}$)**:
  A status LED with a `LIVE` (green) or `PAUSED` (amber) label, followed by the stadium name and tracked sensor count:
  ```text
  (LED) LIVE | Kinexon LPS | NBA Basketball Court (28.65x15.24m) | Active: 10 Sensors
  ```
* **Bottom Footer Bar ($y = H - 32$ to $H - 8\text{ px}$)**:
  Dedicated to runtime hotkey shortcuts and real-time toggle states:
  ```text
  Hotkeys: [Space] Pause | [C] Chevrons (ON) | [T] Trails (ON) | [1/P] Std [2/F] FIFA [3/N] NBA | [S] Snap | [Q] Quit
  ```
  Positioning keys exclusively in the footer completely prevents horizontal overlap on narrow canvas widths while keeping the top status bar clear and readable.

---

## 6. ZeroMQ Transport Protocol & Messaging Architecture (`lib/zmq`)

High-frequency telemetry distribution across the LPS pipeline is decoupled through a dedicated, header-only C++20 transport library located in [`lib/zmq/`](../lib/zmq/) (API summary in its [README](../lib/zmq/README.md)).

### 6.1 Why ZeroMQ
ZeroMQ needs no broker: the generator's PUB socket sends straight to each subscriber over `tcp://` (or `ipc://`), so there is no extra hop and no daemon to run. It also delivers whole messages rather than a byte stream, so one `zmq::message_t` carries exactly one serialized `Position` and no framing code is needed.

### 6.2 Publisher and Subscriber
Both classes are RAII wrappers that own a one-thread `zmq::context_t` and one socket, and set `linger = 0` so a port is released at once on exit and a restarted generator can re-bind immediately.
- **`ZmqPublisher`** ([`zmq_publisher.h`](../lib/zmq/zmq_publisher.h)) binds a PUB socket with `sndhwm = 1000`. When a subscriber falls behind, ZeroMQ drops messages instead of queueing without limit: for live tracking, current positions matter more than old ones. `Send()` serializes each message straight into a `zmq::message_t` sized with `ByteSizeLong()`, with no intermediate string.
- **`ZmqSubscriber`** ([`zmq_subscriber.h`](../lib/zmq/zmq_subscriber.h)) connects a SUB socket subscribed to all messages (`""`). `Recv()` returns `false` when a signal interrupts it (`EINTR`), when `dontwait` finds no message (the viewer drains its queue this way without blocking), or when the payload does not parse; other ZeroMQ errors are re-thrown.

---

## 7. Verification & Test Coverage

Line coverage is measured with GCC 13 and `gcovr` over the generator, subscriber, viewer, and `lib/`, including their tests: **3,208 / 3,219 lines execute (99.7%)**. Every production source line is executed except two closing braces, of `SimpleViewerEngine::RenderFrame()` and `CreateCustomPlayers()`, which gcov attributes to compiler-generated exception-cleanup paths. The other nine unexecuted lines are defensive failure branches inside the tests themselves.

CTest runs:
- **`SimpleTests`:** Velocity clamping, elastic boundary reflection, custom field bounds, noise envelope bounds, Protocol Buffers wire serialization, grid player layout, strict CLI parsing (invalid, out-of-range, and boundary values), ZeroMQ publishing, and engine lifecycle via `ScopedEngineRun`.
- **`SubscriberTests`:** Serialization roundtrip, corrupted payload rejection, zero-speed first tick, multi-tick velocity accuracy, non-monotonic timestamps, missing position submessages, multi-sensor independence, live ZeroMQ reception, and engine lifecycle.
- **`SimpleViewerTests`:** CLI parsing (unknown options, missing values, strict numbers, preset/dimension ordering), coordinate projection, stadium presets and detection, palette wrapping, chevrons, key decoding (including extended keys and modifier bits), HUD layout, snapshot writing and failure reporting, pitch switching, ZeroMQ ingestion, and interactive lifecycle driven from the main thread.
- **`ZmqTests`:** Publisher/subscriber socket options, non-blocking receive, corrupted payload rejection, Protobuf roundtrip, ordered streaming, zero-linger rebinding, and error propagation.
- **`UtilTests`:** [`ScopedEngineRun`](../lib/util/README.md) running-flag management, signal handler restoration, `SIGINT` interception, and exception safety.
- **CLI tests:** `--help` output, invalid and unknown arguments, missing values, bad endpoints (clean exit instead of abort), invalid generator numbers, and snapshot success/failure, run against the real `simple`, `subscriber`, and `simple_viewer` binaries.
- **`CliLifecycleTests`:** [`tools/test_cli_lifecycle.py`](../tools/test_cli_lifecycle.py) starts the binaries, checks clean `SIGINT` shutdown, and verifies that a second generator on an already-bound port exits with a clear error.

CI additionally runs clang-format, clang-tidy (all findings are errors), an AddressSanitizer/UndefinedBehaviorSanitizer build of the full suite, and the Docker image build.

---

## 8. Out-of-Scope Capabilities & Future Roadmap

For technical capabilities identified for future architectural phases (including Helbing Social Force inter-agent collision avoidance, Hookean boundary steering, goalkeeper penalty box spatial confinement, biomechanical running gait vertical oscillation, multi-threaded MPSC concurrency, and digital low-pass velocity filtering), see the [Future Roadmap & Out-of-Scope Features](../README.md#future-roadmap--out-of-scope-features) chapter in the main repository [`README.md`](../README.md).
