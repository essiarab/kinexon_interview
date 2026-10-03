# Bolt's Journal - Critical Performance Learnings

## 2026-03-30 - Breadcrumb Trail Screen Coordinate Projection Caching
**Learning:** When rendering sequential line segments (breadcrumbs/trails) in 2D graphic pipelines, each segment `i` connects `trail[i-1]` to `trail[i]`. Naively converting both points to screen space on every iteration doubles the coordinate conversion overhead (`ToScreen` called `2 * (N - 1)` times instead of `N` times). Caching `prev_p` across iterations halves the coordinate projection calculations for trail rendering.
**Action:** When drawing connected line strips or polyline segments, project the start vertex once before the loop and reuse `curr_p` as `prev_p` for consecutive segments.
