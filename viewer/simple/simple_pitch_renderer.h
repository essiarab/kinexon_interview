// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Composite frame renderer orchestrating pitch geometry, player badges, motion trails, and HUD.

#ifndef KINEXON_SIMPLE_PITCH_RENDERER_H_
#define KINEXON_SIMPLE_PITCH_RENDERER_H_

#include <memory>
#include <opencv2/core.hpp>
#include <unordered_map>

#include "hud_renderer.h"
#include "pitch_renderer.h"
#include "player_renderer.h"
#include "simple_sensor_track.h"
#include "simple_view_config.h"
#include "stadium_preset.h"

namespace kinexon {
namespace simple_viewer {

// ============================================================================
// Render Options
// ============================================================================

/// \brief Rendering display configuration options for pitch overlays.
struct RenderOptions {
  bool show_trails{true};
  bool is_paused{false};
  bool show_chevrons{true};
};

// ============================================================================
// Simple Pitch / Scene Composite Renderer
// ============================================================================

/// \brief Composite scene orchestrator coordinating stadium pitch geometry,
/// athlete discs, velocity chevrons, motion trails, and heads-up display overlays.
class SimplePitchRenderer {
 public:
  using RenderOptions = ::kinexon::simple_viewer::RenderOptions;

  // --------------------------------------------------------------------------
  // Core Composite Scene Pipeline
  // --------------------------------------------------------------------------

  /// \brief Fully renders a frame using the specified IPitchRenderer strategy and options.
  static void Render(cv::Mat& canvas, const SimpleViewConfig& config,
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

  /// \brief Render overload accepting boolean flags for backward compatibility.
  static void Render(cv::Mat& canvas, const SimpleViewConfig& config,
                     const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                     const IPitchRenderer& pitch_renderer, bool show_trails, bool is_paused,
                     bool show_chevrons) {
    Render(canvas, config, tracks, pitch_renderer,
           RenderOptions{show_trails, is_paused, show_chevrons});
  }

  /// \brief Default Render overload using the configured stadium flag with RenderOptions.
  static void Render(cv::Mat& canvas, const SimpleViewConfig& config,
                     const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                     const RenderOptions& options = RenderOptions()) {
    auto renderer = CreatePitchRendererFromFlag(config.stadium_flag);
    Render(canvas, config, tracks, *renderer, options);
  }

  /// \brief Default Render overload using the configured stadium flag with boolean flags.
  static void Render(cv::Mat& canvas, const SimpleViewConfig& config,
                     const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                     bool show_trails, bool is_paused, bool show_chevrons) {
    Render(canvas, config, tracks, RenderOptions{show_trails, is_paused, show_chevrons});
  }

  // --------------------------------------------------------------------------
  // Backward-Compatible Pitch Forwarding Wrappers
  // --------------------------------------------------------------------------

  /// \brief Delegates pitch drawing to the pluggable IPitchRenderer strategy.
  static void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config,
                        const IPitchRenderer& pitch_renderer) {
    PitchRenderer::DrawPitch(canvas, config, pitch_renderer);
  }

  /// \brief Default pitch drawing overload resolving renderer via config.stadium_flag.
  static void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) {
    auto default_renderer = CreatePitchRendererFromFlag(config.stadium_flag);
    PitchRenderer::DrawPitch(canvas, config, *default_renderer);
  }

  // --------------------------------------------------------------------------
  // Backward-Compatible Player & Trail Forwarding Wrappers
  // --------------------------------------------------------------------------

  /// \brief Renders fading motion breadcrumbs for all tracked sensors.
  static void DrawTrails(cv::Mat& canvas,
                         const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                         const SimpleViewConfig& config) {
    PlayerRenderer::DrawTrails(canvas, tracks, config);
  }

  /// \brief Renders a directional velocity orientation chevron (heading arrow).
  static void DrawDirectionChevron(cv::Mat& canvas, const cv::Point2i& center, float heading_rad) {
    PlayerRenderer::DrawDirectionChevron(canvas, center, heading_rad);
  }

  /// \brief Renders circular athlete disc with drop shadow and core center.
  static void DrawAthleteMarker(cv::Mat& canvas, const cv::Point2i& center,
                                const cv::Scalar& color) {
    PlayerRenderer::DrawAthleteMarker(canvas, center, color);
  }

  /// \brief Renders high-contrast athlete ID and speed annotations with dark halo outline.
  static void DrawAthleteLabel(cv::Mat& canvas, const cv::Point2i& center, uint64_t sid,
                               double speed_mps) {
    PlayerRenderer::DrawAthleteLabel(canvas, center, sid, speed_mps);
  }

  /// \brief Renders an individual athlete marker, direction chevron, and high-contrast label.
  static void DrawPlayerBadge(cv::Mat& canvas, uint64_t sid, const SimpleSensorTrack& track,
                              const SimpleViewConfig& config, bool show_chevrons = true) {
    PlayerRenderer::DrawPlayerBadge(canvas, sid, track, config, show_chevrons);
  }

  /// \brief Renders all athlete discs, orientation chevrons, and labels.
  static void DrawPlayers(cv::Mat& canvas,
                          const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                          const SimpleViewConfig& config, bool show_chevrons = true) {
    PlayerRenderer::DrawPlayers(canvas, tracks, config, show_chevrons);
  }

  // --------------------------------------------------------------------------
  // Backward-Compatible HUD Forwarding Wrappers
  // --------------------------------------------------------------------------

  /// \brief Draws a translucent backdrop rectangle with a clean border.
  static void DrawTranslucentBar(cv::Mat& canvas, const cv::Rect& rect,
                                 const cv::Scalar& color = HudTheme::kBarBackdrop,
                                 double alpha = HudTheme::kBarAlpha) {
    HudRenderer::DrawTranslucentBar(canvas, rect, color, alpha);
  }

  /// \brief Renders the top HUD header banner with status pill and stadium metadata.
  static void DrawHudHeader(cv::Mat& canvas, size_t active_sensors, const SimpleViewConfig& config,
                            bool is_paused = false) {
    HudRenderer::DrawHudHeader(canvas, active_sensors, config, is_paused);
  }

  /// \brief Renders the bottom HUD footer bar with the interactive key controls legend.
  static void DrawHudFooter(cv::Mat& canvas, const SimpleViewConfig& config,
                            bool show_trails = true, bool show_chevrons = true) {
    HudRenderer::DrawHudFooter(canvas, config, show_trails, show_chevrons);
  }

  /// \brief Composite HUD rendering function.
  static void DrawHud(cv::Mat& canvas, size_t active_sensors, const SimpleViewConfig& config,
                      bool is_paused = false, bool show_trails = true, bool show_chevrons = true) {
    HudRenderer::DrawHud(canvas, active_sensors, config, is_paused, show_trails, show_chevrons);
  }

  /// \brief Renders empty-state placeholder card when no telemetry packets have been received.
  static void DrawEmptyState(cv::Mat& canvas, const SimpleViewConfig& config) {
    HudRenderer::DrawEmptyState(canvas, config);
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_PITCH_RENDERER_H_
