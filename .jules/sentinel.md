## 2026-03-30 - Validate Non-Finite Floating Point Inputs in C++ CLI Parsers
**Vulnerability:** `std::stof` accepts `"inf"` and `"nan"` strings, producing non-finite floating-point numbers. When used for timeout or duration termination conditions (e.g., `elapsed >= target_duration`), passing `inf` causes comparisons to always evaluate false, leading to infinite execution loops / Denial of Service.
**Learning:** Always validate numeric floating-point arguments using `std::isfinite` in CLI parsers before using them in control flow or termination conditions.
**Prevention:** Encapsulate strict numeric parsing with `std::isfinite(val)` checks alongside range validation (`val >= 0.0f`).
