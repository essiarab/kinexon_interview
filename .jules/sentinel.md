## 2026-03-30 - Non-finite float input validation in telemetry ingestion
**Vulnerability:** Untrusted ZeroMQ stream payloads containing `NaN` or `Inf` floating-point coordinates cause undefined behavior in C++ during integer screen coordinate casting (`static_cast<int>(std::round(...))`) and propagate invalid state through kinematic speed calculations.
**Learning:** Protobuf wire deserialization accepts `NaN` and `Inf` values without throwing errors, bypassing standard field existence checks (`has_position_m()`).
**Prevention:** Always validate floating-point spatial coordinates using `std::isfinite()` before updating physical tracking history, computing derivatives, or passing to rendering pipelines.
