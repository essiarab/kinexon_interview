## 2026-03-30 - TLS Overhead on Hot Execution Paths
**Learning:** Adding `thread_local` to `std::uniform_real_distribution` inside hot functions (like `ToProto`) introduces TLS (thread-local storage) lookup overhead on every invocation, regressing performance by ~10% (60.8ms -> 67.0ms).
**Action:** Prefer local stack-allocated distribution or class members over `thread_local` inside high-frequency function calls.
