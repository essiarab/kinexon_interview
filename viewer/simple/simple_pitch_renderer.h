// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Layered pitch, breadcrumb trail, player disc, and HUD rendering functions.

#ifndef KINEXON_SIMPLE_PITCH_RENDERER_H_
#define KINEXON_SIMPLE_PITCH_RENDERER_H_

#include <format>
#include <memory>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <string>
#include <unordered_map>

#include "pitch_renderer.h"
#include "simple_sensor_track.h"
#include "simple_view_config.h"
#include "stadium_preset.h"

namespace kinexon {
namespace simple_viewer {

// ============================================================================
// Simple Pitch Renderer Class
// ============================================================================

/// \brief Pitch-agnostic composite renderer coordinating pitch geometry,
/// breadcrumbs, players, and HUD overlays.
class SimplePitchRenderer {
 public:
  /// \brief Delegates pitch drawing to the pluggable IPitchRenderer strategy.
  static void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config,
                        const IPitchRenderer& pitch_renderer) {
    pitch_renderer.DrawPitch(canvas, config);
  }

  /// \brief Default pitch drawing overload resolving renderer via config.stadium_flag.
  static void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) {
    auto default_renderer = CreatePitchRendererFromFlag(config.stadium_flag);
    default_renderer->DrawPitch(canvas, config);
  }

  static void DrawTrails(cv::Mat& canvas,
                         const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                         const SimpleViewConfig& config) {
    for (const auto& [sid, track] : tracks) {
      (void)sid;
      const auto& trail = track.Trail();
      for (size_t i = 1; i < trail.size(); ++i) {
        float alpha = static_cast<float>(i) / static_cast<float>(trail.size());
        cv::Scalar trail_color = track.Color() * alpha;
        cv::Point2i p1 = config.ToScreen(trail[i - 1].x, trail[i - 1].y);
        cv::Point2i p2 = config.ToScreen(trail[i].x, trail[i].y);
        cv::line(canvas, p1, p2, trail_color, 2, cv::LINE_AA);
      }
    }
  }

  static void DrawPlayers(cv::Mat& canvas,
                          const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                          const SimpleViewConfig& config) {
    for (const auto& [sid, track] : tracks) {
      cv::Point2i pos = config.ToScreen(track.X(), track.Y());

      // Drop shadow
      cv::circle(canvas, pos, 12, cv::Scalar(0, 0, 0), -1, cv::LINE_AA);
      // Colored player disc
      cv::circle(canvas, pos, 10, track.Color(), -1, cv::LINE_AA);
      // Core white center
      cv::circle(canvas, pos, 3, cv::Scalar(255, 255, 255), -1, cv::LINE_AA);

      // Annotations
      std::string id_text = std::format("S{}", sid);
      std::string speed_text = std::format("{:.1f}m/s", track.Speed());

      cv::putText(canvas, id_text, cv::Point(pos.x + 14, pos.y + 4), cv::FONT_HERSHEY_SIMPLEX, 0.45,
                  Palette::kTextPrimary, 1, cv::LINE_AA);
      cv::putText(canvas, speed_text, cv::Point(pos.x + 14, pos.y + 16), cv::FONT_HERSHEY_SIMPLEX,
                  0.35, Palette::kTextSecondary, 1, cv::LINE_AA);
    }
  }

  static void DrawHud(cv::Mat& canvas, size_t active_sensors, const SimpleViewConfig& config) {
    // Top Header Banner (y = 22)
    std::string header = std::format("Kinexon Simple LPS Viewer | {} | Active: {} Sensors",
                                     config.stadium_name, active_sensors);
    cv::putText(canvas, header, cv::Point(config.margin_px, 22), cv::FONT_HERSHEY_SIMPLEX, 0.48,
                Palette::kTextPrimary, 1, cv::LINE_AA);

    std::string hotkey = "[Q] / [Esc] Quit";
    cv::Size hotkey_size = cv::getTextSize(hotkey, cv::FONT_HERSHEY_SIMPLEX, 0.42, 1, nullptr);
    cv::putText(canvas, hotkey,
                cv::Point(config.canvas_width_px - config.margin_px - hotkey_size.width, 22),
                cv::FONT_HERSHEY_SIMPLEX, 0.42, Palette::kTextSecondary, 1, cv::LINE_AA);

    // Bottom Footer Legend
    int bottom_y = config.canvas_height_px - 16;
    std::string legend =
        "Simple 2D tracking view | Instantaneous velocity (m/s) | S1-S10 individual sensor colors";
    cv::putText(canvas, legend, cv::Point(config.margin_px, bottom_y), cv::FONT_HERSHEY_SIMPLEX,
                0.36, Palette::kTextSecondary, 1, cv::LINE_AA);
  }

  static void DrawEmptyState(cv::Mat& canvas, const SimpleViewConfig& config) {
    cv::Point center = config.ToScreen(config.field_length_m / 2.0f, config.field_width_m / 2.0f);

    std::string line1 = "Waiting for telemetry feed...";
    std::string line2 = std::format("Listening on {}", config.endpoint);

    int baseline = 0;
    cv::Size size1 = cv::getTextSize(line1, cv::FONT_HERSHEY_SIMPLEX, 0.48, 1, &baseline);
    cv::Size size2 = cv::getTextSize(line2, cv::FONT_HERSHEY_SIMPLEX, 0.38, 1, &baseline);

    int box_w = std::max(size1.width, size2.width) + 36;
    int box_h = 60;
    cv::Rect box(center.x - box_w / 2, center.y - box_h / 2, box_w, box_h);

    cv::Mat overlay;
    canvas.copyTo(overlay);
    cv::rectangle(overlay, box, cv::Scalar(15, 30, 15), -1);
    cv::rectangle(overlay, box, Palette::kWhiteLines, 1, cv::LINE_AA);
    cv::addWeighted(overlay, 0.75, canvas, 0.25, 0, canvas);

    cv::putText(canvas, line1, cv::Point(center.x - size1.width / 2, center.y - 6),
                cv::FONT_HERSHEY_SIMPLEX, 0.48, Palette::kTextPrimary, 1, cv::LINE_AA);
    cv::putText(canvas, line2, cv::Point(center.x - size2.width / 2, center.y + 16),
                cv::FONT_HERSHEY_SIMPLEX, 0.38, Palette::kTextSecondary, 1, cv::LINE_AA);
  }

  /// \brief Fully renders a frame using the specified IPitchRenderer.
  static void Render(cv::Mat& canvas, const SimpleViewConfig& config,
                     const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                     const IPitchRenderer& pitch_renderer) {
    DrawPitch(canvas, config, pitch_renderer);
    if (tracks.empty()) {
      DrawEmptyState(canvas, config);
    } else {
      DrawTrails(canvas, tracks, config);
      DrawPlayers(canvas, tracks, config);
    }
    DrawHud(canvas, tracks.size(), config);
  }

  /// \brief Default Render overload using the configured stadium flag.
  static void Render(cv::Mat& canvas, const SimpleViewConfig& config,
                     const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks) {
    auto renderer = CreatePitchRendererFromFlag(config.stadium_flag);
    Render(canvas, config, tracks, *renderer);
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_PITCH_RENDERER_H_
