// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Object-oriented composite scene rendering pipeline.

#ifndef KINEXON_SIMPLE_SCENE_RENDERER_H_
#define KINEXON_SIMPLE_SCENE_RENDERER_H_

#include <opencv2/core.hpp>
#include <unordered_map>

#include "hud_renderer.h"
#include "pitch_renderer.h"
#include "player_renderer.h"
#include "simple_sensor_track.h"
#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {

/// \brief Rendering display configuration options for pitch overlays.
struct RenderOptions {
  bool show_trails{true};
  bool is_paused{false};
  bool show_chevrons{true};
};

/// \brief Composite scene rendering engine orchestrating the 3-stage visual pipeline:
/// Pitch Surface -> Athlete Markers & Motion Trails -> HUD Overlays.
class SceneRenderer {
 public:
  SceneRenderer() = default;

  /// \brief Renders a complete frame by executing the 3-step visual pass pipeline.
  static void RenderScene(cv::Mat& canvas, const SimpleViewConfig& config,
                          const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                          const IPitchRenderer& pitch_renderer,
                          const RenderOptions& options = RenderOptions()) {
    PitchRenderer::DrawPitch(canvas, config, pitch_renderer);
    if (tracks.empty()) {
      HudRenderer::DrawEmptyState(canvas, config);
    } else {
      if (options.show_trails) {
        PlayerRenderer::DrawTrails(canvas, tracks, config);
      }
      PlayerRenderer::DrawPlayers(canvas, tracks, config, options.show_chevrons);
    }
    HudRenderer::DrawHud(canvas, tracks.size(), config, options.is_paused, options.show_trails,
                         options.show_chevrons);
  }

  /// \brief Static helper delegating to default SceneRenderer pipeline.
  static void Render(cv::Mat& canvas, const SimpleViewConfig& config,
                     const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                     const IPitchRenderer& pitch_renderer,
                     const RenderOptions& options = RenderOptions()) {
    RenderScene(canvas, config, tracks, pitch_renderer, options);
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_SCENE_RENDERER_H_
