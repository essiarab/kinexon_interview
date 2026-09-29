# Sentinel Security Journal

## 2026-03-30 - Reject Non-Finite Coordinates in Telemetry Deserialization
**Vulnerability:** Deserialization of Protobuf telemetry payloads without checking coordinate floating-point validity allowed `NaN` and `Inf` values to poison sensor kinematics and trail buffers.
**Learning:** Raw numeric values in telemetry streams (like `x_m`, `y_m`, `z_m`) can hold non-finite values (`NaN`/`Inf`) due to sensor corruption or malicious packet injection. Passing non-finite numbers into distance/speed calculations or UI rendering functions causes Floating Point Exceptions (FPE) and OpenCV drawing/coordinate projection errors.
**Prevention:** Always validate numeric coordinates using `std::isfinite` before updating state, computing velocity/dt, or pushing to UI breadcrumb trails.
