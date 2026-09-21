// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Layered pitch, breadcrumb trail, player disc, and HUD rendering functions.

#ifndef KINEXON_SIMPLE_PITCH_RENDERER_H_
#define KINEXON_SIMPLE_PITCH_RENDERER_H_

#include <iomanip>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <sstream>
#include <string>
#include <unordered_map>

#include "simple_sensor_track.h"
#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {

// ============================================================================
// Simple Pitch Renderer Class
// ============================================================================

/// \brief Dedicated static renderer for pitch geometry, breadcrumbs, players, and HUD.
class SimplePitchRenderer {
 public:
  static void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) {
    // 1. Background pitch canvas
    canvas.setTo(Palette::kGrass);

    // 2. Outer boundary perimeter
    cv::Point tl = config.ToScreen(0.0f, config.field_width_m);
    cv::Point br = config.ToScreen(config.field_length_m, 0.0f);
    cv::rectangle(canvas, cv::Rect(tl, br), Palette::kWhiteLines, 2);

    // 3. Halfway line
    float half_len = config.field_length_m / 2.0f;
    cv::line(canvas, config.ToScreen(half_len, 0.0f),
             config.ToScreen(half_len, config.field_width_m), Palette::kWhiteLines, 2, cv::LINE_AA);

    // 4. Center circle (9.15m radius) and center spot
    cv::Point center = config.ToScreen(half_len, config.field_width_m / 2.0f);
    cv::circle(canvas, center, config.ToPixels(9.15f), Palette::kWhiteLines, 2, cv::LINE_AA);
    cv::circle(canvas, center, 4, Palette::kWhiteLines, -1, cv::LINE_AA);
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
      std::string id_text = "S" + std::to_string(sid);
      std::stringstream speed_ss;
      speed_ss << std::fixed << std::setprecision(1) << track.Speed() << "m/s";

      cv::putText(canvas, id_text, cv::Point(pos.x + 14, pos.y + 4), cv::FONT_HERSHEY_SIMPLEX, 0.45,
                  Palette::kTextPrimary, 1, cv::LINE_AA);
      cv::putText(canvas, speed_ss.str(), cv::Point(pos.x + 14, pos.y + 16),
                  cv::FONT_HERSHEY_SIMPLEX, 0.35, Palette::kTextSecondary, 1, cv::LINE_AA);
    }
  }

  static void DrawHud(cv::Mat& canvas, size_t active_sensors, const SimpleViewConfig& config) {
    // 1. Semi-transparent dark background banners constrained strictly to HUD ROI rectangles
    int top_banner_height = config.margin_px - 10;
    if (top_banner_height > 0) {
      cv::Rect top_rect(0, 0, config.canvas_width_px, top_banner_height);
      cv::Mat top_roi = canvas(top_rect);
      cv::Mat top_overlay = top_roi.clone();
      top_overlay.setTo(cv::Scalar(15, 20, 25));
      cv::addWeighted(top_overlay, 0.85, top_roi, 0.15, 0, top_roi);
    }

    int footer_start_y = config.canvas_height_px - config.margin_px + 10;
    int footer_banner_height = config.margin_px - 10;
    if (footer_start_y < config.canvas_height_px && footer_banner_height > 0) {
      cv::Rect footer_rect(0, footer_start_y, config.canvas_width_px, footer_banner_height);
      cv::Mat footer_roi = canvas(footer_rect);
      cv::Mat footer_overlay = footer_roi.clone();
      footer_overlay.setTo(cv::Scalar(15, 20, 25));
      cv::addWeighted(footer_overlay, 0.85, footer_roi, 0.15, 0, footer_roi);
    }

    // Top Header Banner (y = 22)
    std::stringstream ss;
    ss << "Kinexon Simple LPS Viewer | Active: " << active_sensors
       << " Sensors | Field: " << static_cast<int>(config.field_length_m) << "x"
       << static_cast<int>(config.field_width_m) << "m";
    cv::putText(canvas, ss.str(), cv::Point(config.margin_px, 22), cv::FONT_HERSHEY_SIMPLEX, 0.48,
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
    std::string line2 = "Listening on " + config.endpoint;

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

  static void Render(cv::Mat& canvas, const SimpleViewConfig& config,
                     const std::unordered_map<uint64_t, SimpleSensorTrack>& tracks) {
    DrawPitch(canvas, config);
    if (tracks.empty()) {
      DrawEmptyState(canvas, config);
    } else {
      DrawTrails(canvas, tracks, config);
      DrawPlayers(canvas, tracks, config);
    }
    DrawHud(canvas, tracks.size(), config);
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_PITCH_RENDERER_H_
