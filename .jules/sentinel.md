## 2026-03-31 - Unsanitized Floating-Point Telemetry Positions
**Vulnerability:** Non-finite floating-point positions (NaN/Inf) received over ZeroMQ telemetry stream were processed without validation in `SensorState` and `SimpleSensorTrack`.
**Learning:** In C++, converting NaN/Inf to `int` via `static_cast<int>(std::round(...))` during pixel coordinate projection (`ToScreen`) triggers undefined behavior and invalid coordinates (`INT_MIN`), causing OpenCV rendering assertions or visualizer crashes.
**Prevention:** Always validate all incoming floating-point telemetry coordinates with `std::isfinite()` before updating sensor state or passing values to coordinate conversion and rendering logic.
