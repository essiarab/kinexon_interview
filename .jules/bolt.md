## 2026-03-30 - C++ Thread-Local Storage overhead in microbenchmarks
**Learning:** Replacing stack-allocated `std::uniform_real_distribution` with `static thread_local` distributions added thread-local storage lookup overhead per iteration, degrading benchmark latency from ~2.65 ns/op to ~4.25 ns/op in C++20/GCC.
**Action:** Measure micro-optimizations with benchmarks before keeping them, and avoid introducing `thread_local` overhead inside tight hot loops unless construction cost is demonstrably heavier than TLS access.
