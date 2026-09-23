// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Athlete marker, velocity heading chevron, telemetry label, and motion trail rendering.

#ifndef KINEXON_SIMPLE_PLAYER_RENDERER_H_
#define KINEXON_SIMPLE_PLAYER_RENDERER_H_

#include <cmath>
#include <cstdint>
#include <format>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <string>
#include <unordered_map>
#include <vector>

#include "simple_sensor_track.h"
#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {

// ============================================================================
// Player / Athlete Renderer
// ============================================================================

/// \brief Specialized renderer responsible for visualizing athletes, velocity orientation
/// chevrons, speed/ID labels, and fading motion breadcrumbs.
class PlayerRenderer {
 public:
  static constexpr float kMinChevronSpeedMps = 0.2f;

  /// \brief Renders fading motion breadcrumbs for all tracked sensors.
  static void DrawTrails(cv::Mat& canvas,
                         const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                         const SimpleViewConfig& config) {
    for (const auto& [sid, track] : tracks) {
      (void)sid;
      const auto& trail = track.Trail();
      if (trail.size() < 2) {
        continue;
      }

      // Performance Optimization: Precompute reciprocal of trail size to replace
      // floating point division with multiplication in inner loop, and chain screen
      // points (prev_pt = curr_pt) to cut ToScreen() coordinate projections in half.
      const float inv_trail_size = 1.0f / static_cast<float>(trail.size());
      const cv::Scalar& track_color = track.Color();
      cv::Point2i prev_pt = config.ToScreen(trail[0].x, trail[0].y);

      for (size_t i = 1; i < trail.size(); ++i) {
        const float alpha = static_cast<float>(i) * inv_trail_size;
        const cv::Scalar trail_color = track_color * alpha;
        const cv::Point2i curr_pt = config.ToScreen(trail[i].x, trail[i].y);
        cv::line(canvas, prev_pt, curr_pt, trail_color, 2, cv::LINE_AA);
        prev_pt = curr_pt;
      }
    }
  }

  /// \brief Renders a directional velocity orientation chevron (heading arrow).
  static void DrawDirectionChevron(cv::Mat& canvas, const cv::Point2i& center, float heading_rad) {
    // Screen Y is inverted relative to Cartesian pitch Y: phi_screen = -heading_rad
    const float screen_angle = -heading_rad;
    const float ux = std::cos(screen_angle);
    const float uy = std::sin(screen_angle);

    // Chevron geometry: tip at R=19, base wings at R=11 spread +/- 6px
    std::vector<cv::Point> pts = {
        cv::Point(center.x + static_cast<int>(std::round(19.0f * ux)),
                  center.y + static_cast<int>(std::round(19.0f * uy))),
        cv::Point(center.x + static_cast<int>(std::round(11.0f * ux - 6.0f * uy)),
                  center.y + static_cast<int>(std::round(11.0f * uy + 6.0f * ux))),
        cv::Point(center.x + static_cast<int>(std::round(11.0f * ux + 6.0f * uy)),
                  center.y + static_cast<int>(std::round(11.0f * uy - 6.0f * ux)))};

    // Dark drop shadow
    std::vector<cv::Point> shadow_pts = {pts[0] + cv::Point(1, 1), pts[1] + cv::Point(1, 1),
                                         pts[2] + cv::Point(1, 1)};
    cv::fillConvexPoly(canvas, shadow_pts, cv::Scalar(0, 0, 0), cv::LINE_AA);
    // Crisp white fill
    cv::fillConvexPoly(canvas, pts, cv::Scalar(255, 255, 255), cv::LINE_AA);
    // Perimeter outline
    cv::polylines(canvas, pts, true, cv::Scalar(30, 30, 30), 1, cv::LINE_AA);
  }

  /// \brief Renders circular athlete disc with drop shadow and core center.
  static void DrawAthleteMarker(cv::Mat& canvas, const cv::Point2i& center,
                                const cv::Scalar& color) {
    // Drop shadow
    cv::circle(canvas, center, 12, cv::Scalar(0, 0, 0), -1, cv::LINE_AA);
    // Colored athlete disc
    cv::circle(canvas, center, 10, color, -1, cv::LINE_AA);
    // Core white center
    cv::circle(canvas, center, 3, cv::Scalar(255, 255, 255), -1, cv::LINE_AA);
  }

  /// \brief Renders high-contrast athlete ID and speed annotations with dark halo outline.
  static void DrawAthleteLabel(cv::Mat& canvas, const cv::Point2i& center, uint64_t sid,
                               double speed_mps) {
    std::string id_text = std::format("S{}", sid);
    std::string speed_text = std::format("{:.1f}m/s", speed_mps);

    cv::Point id_pt(center.x + 14, center.y + 4);
    cv::Point speed_pt(center.x + 14, center.y + 16);

    // 2px Black halo contour outline for 100% legibility on any surface
    cv::putText(canvas, id_text, id_pt, cv::FONT_HERSHEY_SIMPLEX, 0.45, cv::Scalar(0, 0, 0), 2,
                cv::LINE_AA);
    cv::putText(canvas, id_text, id_pt, cv::FONT_HERSHEY_SIMPLEX, 0.45, Palette::kTextPrimary, 1,
                cv::LINE_AA);

    cv::putText(canvas, speed_text, speed_pt, cv::FONT_HERSHEY_SIMPLEX, 0.35, cv::Scalar(0, 0, 0),
                2, cv::LINE_AA);
    cv::putText(canvas, speed_text, speed_pt, cv::FONT_HERSHEY_SIMPLEX, 0.35,
                Palette::kTextSecondary, 1, cv::LINE_AA);
  }

  /// \brief Renders an individual athlete marker, direction chevron, and high-contrast label.
  static void DrawPlayerBadge(cv::Mat& canvas, uint64_t sid, const SimpleSensorTrack& track,
                              const SimpleViewConfig& config, bool show_chevrons = true) {
    cv::Point2i pos = config.ToScreen(track.X(), track.Y());

    if (show_chevrons && track.HasHeading() && track.Speed() >= kMinChevronSpeedMps) {
      DrawDirectionChevron(canvas, pos, track.HeadingRad());
    }

    DrawAthleteMarker(canvas, pos, track.Color());
    DrawAthleteLabel(canvas, pos, sid, track.Speed());
  }

  /// \brief Renders all athlete discs, orientation chevrons, and labels.
  static void DrawPlayers(cv::Mat& canvas,
                          const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks,
                          const SimpleViewConfig& config, bool show_chevrons = true) {
    for (const auto& [sid, track] : tracks) {
      DrawPlayerBadge(canvas, sid, track, config, show_chevrons);
    }
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_PLAYER_RENDERER_H_
