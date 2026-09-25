## 2026-03-31 - Protobuf ParseFromArray Integer Overflow Defense
**Vulnerability:** Protobuf's `ParseFromArray` accepts `int size`, whereas ZeroMQ message buffer size is `size_t`. Oversized frames exceeding `INT_MAX` cause signed integer overflow and negative size when cast to `int`.
**Learning:** Always validate that `raw.size() <= static_cast<size_t>(std::numeric_limits<int>::max())` before passing `size_t` buffer lengths into Protobuf `ParseFromArray`.
**Prevention:** Enforce explicit bounds checks on transport-layer buffer sizes prior to narrowing numeric conversions.
