# Bolt's Performance Journal - LPS Simulation Platform

## 2026-03-30 - Reusable Thread-Local Vector for Zero-Allocation Telemetry Ingestion
**Learning:** In `TrackManager::Drain`, instantiating a local `std::vector<Position>` on every call creates repeated heap allocations (`malloc`/`free`) on high-frequency rendering/ingestion loops. Using a `thread_local std::vector<Position> batch` buffer (cleared before ingestion) eliminates memory allocations without extending `mutex_` lock hold times over network socket receive operations (`subscriber.Recv`).
**Action:** Re-use thread-local vector buffers for non-blocking packet batches to eliminate heap allocation overhead while keeping socket IO outside coarse mutex locks.
