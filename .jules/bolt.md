## 2026-03-30 - OpenCV Vector Heap Allocations in Render Loop
**Learning:** OpenCV functions like `cv::fillConvexPoly` and `cv::polylines` have overloads that accept raw C-style arrays (`const cv::Point*`), avoiding `std::vector` heap allocation overhead per frame per entity.
**Action:** Use fixed-size stack arrays for small static polygon geometries (e.g. chevrons, arrows, badges) in OpenCV rendering routines instead of `std::vector`.
