## 2026-03-31 - Motion Trail Coordinate Projection & Allocation Optimization
**Learning:** Redundant `ToScreen` coordinate transformations and floating point divisions in 2D pitch rendering loops (like motion trails) introduce unnecessary latency. Precomputing inverted trail sizes and chaining projected screen coordinates reduces projection operations by ~50% without altering visual fidelity.
**Action:** Chain projected screen points (`prev_pt = curr_pt`) in path and trail rendering loops, precompute scale reciprocals, and prefer `std::array` over `std::vector` for fixed lookup palettes.
