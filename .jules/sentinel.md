## 2026-03-31 - Non-Finite Float Validation for Network Telemetry
**Vulnerability:** Malicious or corrupted ZeroMQ Protobuf packets containing `NaN` or `Infinity` floating-point coordinates bypass basic message presence checks and trigger undefined behavior during float-to-int conversion in screen projection (`ToScreen`), causing rendering crashes (DoS) in OpenCV.
**Learning:** Protobuf deserialization succeeds for non-finite `float` values (`NaN`/`Inf`), but converting non-finite floats to integer pixel coordinates in C++ is undefined behavior and breaks OpenCV canvas rendering primitives.
**Prevention:** Always validate numeric range and finiteness (`std::isfinite`) on untrusted network telemetry floats before coordinate transformation or kinematic calculation.
