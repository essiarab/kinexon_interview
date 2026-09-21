# Palette's Journal - Critical UX Learnings

## 2026-03-31 - OpenCV GUI Canvas HUD Backdrop & Readability
**Learning:** Rendering overlay text directly on a dynamic OpenCV canvas canvas (like pitch lawns or animated player motion trails) leads to variable text-to-background contrast, reducing visual accessibility for HUD elements and hotkey labels. Drawing a semi-transparent or solid dark header/footer background banner guarantees fixed high contrast for text annotations regardless of agent locations or pitch background colors.
**Action:** Always draw semi-transparent or high-contrast background rectangle overlays under HUD banner text in custom C++/OpenCV canvas renderers.
