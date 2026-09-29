# Bolt's Journal - Critical Learnings

## 2026-03-30 - Real-Time Rendering & Telemetry Ingestion Hot Paths
**Learning:** In real-time rendering pipelines (OpenCV visualizers), point projection functions (`ToScreen`) called inside trail loops account for unnecessary overhead if adjacent segment endpoints are re-projected redundantly. Reusing `p1 = p2` halves point projections per trail. Additionally, repeatedly allocating temporary containers (`std::vector<Position> batch`) in frame-by-frame polling loops introduces avoidable heap allocation thrashing.
**Action:** Always inspect inner rendering loops for point re-projection and frame-draining loops for unnecessary vector batching.
