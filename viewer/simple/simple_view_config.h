// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Defines field dimensions, canvas sizing, coordinate projection, and CLI argument parsing.

#ifndef KINEXON_SIMPLE_VIEW_CONFIG_H_
#define KINEXON_SIMPLE_VIEW_CONFIG_H_

#include <cmath>
#include <cstdint>
#include <format>
#include <iostream>
#include <opencv2/core.hpp>
#include <string>

namespace kinexon {
namespace simple_viewer {

// ============================================================================
// Fixed Pitch Dimensions & Display Constants
// ============================================================================

constexpr float kFieldLengthM = 100.0f;
constexpr float kFieldWidthM = 100.0f;
constexpr float kScalePxPerM = 8.0f;
constexpr int kMarginPx = 50;
constexpr int kCanvasWidthPx = 900;
constexpr int kCanvasHeightPx = 900;

// ============================================================================
// Simple Pitch Coordinate Mapping & Configuration
// ============================================================================

class IPitchRenderer;

struct SimpleViewConfig {
  float field_length_m{kFieldLengthM};
  float field_width_m{kFieldWidthM};
  float scale_px_per_m{kScalePxPerM};
  int margin_px{kMarginPx};
  int canvas_width_px{kCanvasWidthPx};
  int canvas_height_px{kCanvasHeightPx};

  std::string endpoint{"tcp://localhost:5556"};
  std::string window_title{"Kinexon Simple LPS Viewer (100x100m)"};
  std::string stadium_flag{"--standard"};
  std::string stadium_name{"Standard Pitch (100x100m)"};
  std::string snapshot_path;
  int snapshot_frames{15};
  float snapshot_duration_s{0.0f};
  bool help_requested{false};
  bool error{false};
  std::string error_msg;

  SimpleViewConfig() { RecalculateDimensions(); }

  void ApplyStadium(const IPitchRenderer& renderer);

  void SetFifa() {
    field_length_m = 105.0f;
    field_width_m = 68.0f;
    scale_px_per_m = 10.0f;
    stadium_flag = "--fifa";
    stadium_name = "FIFA Regulation Pitch (105x68m)";
    RecalculateDimensions();
  }

  void SetNba() {
    field_length_m = 28.65f;
    field_width_m = 15.24f;
    scale_px_per_m = 28.0f;
    stadium_flag = "--nba";
    stadium_name = "NBA Basketball Court (28.65x15.24m)";
    RecalculateDimensions();
  }

  void SetStandard() {
    field_length_m = 100.0f;
    field_width_m = 100.0f;
    scale_px_per_m = 8.0f;
    stadium_flag = "--standard";
    stadium_name = "Standard Pitch (100x100m)";
    RecalculateDimensions();
  }

  void SetDimensions(float length_m, float width_m) {
    field_length_m = length_m;
    field_width_m = width_m;
    if (std::abs(length_m - 105.0f) < 0.1f && std::abs(width_m - 68.0f) < 0.1f) {
      stadium_flag = "--fifa";
      stadium_name = "FIFA Regulation Pitch (105x68m)";
      scale_px_per_m = 10.0f;
    } else if (std::abs(length_m - 28.65f) < 0.1f && std::abs(width_m - 15.24f) < 0.1f) {
      stadium_flag = "--nba";
      stadium_name = "NBA Basketball Court (28.65x15.24m)";
      scale_px_per_m = 28.0f;
    } else if (std::abs(length_m - 100.0f) < 0.1f && std::abs(width_m - 100.0f) < 0.1f) {
      stadium_flag = "--standard";
      stadium_name = "Standard Pitch (100x100m)";
      scale_px_per_m = 8.0f;
    } else {
      stadium_flag = "--custom";
      stadium_name = std::format("Custom Pitch ({:.0f}x{:.0f}m)", length_m, width_m);
    }
    RecalculateDimensions();
  }

  void RecalculateDimensions() {
    canvas_width_px = static_cast<int>(std::round(field_length_m * scale_px_per_m)) + 2 * margin_px;
    canvas_height_px = static_cast<int>(std::round(field_width_m * scale_px_per_m)) + 2 * margin_px;
    window_title = std::format("Kinexon Simple LPS Viewer - {} ({}x{}m)", stadium_name,
                               static_cast<int>(field_length_m), static_cast<int>(field_width_m));
  }

  [[nodiscard]] cv::Point2i ToScreen(float x_m, float y_m) const {
    int px = margin_px + static_cast<int>(std::round(x_m * scale_px_per_m));
    int py = margin_px + static_cast<int>(std::round((field_width_m - y_m) * scale_px_per_m));
    return {px, py};
  }

  [[nodiscard]] cv::Point2i ToScreen(const cv::Point2f& pt) const { return ToScreen(pt.x, pt.y); }

  [[nodiscard]] int ToPixels(float distance_m) const {
    return static_cast<int>(std::round(distance_m * scale_px_per_m));
  }

  [[nodiscard]] cv::Rect PitchRectPx() const {
    int w = ToPixels(field_length_m);
    int h = ToPixels(field_width_m);
    return cv::Rect(margin_px, margin_px, w, h);
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#include "command_line_parser.h"

#endif  // KINEXON_SIMPLE_VIEW_CONFIG_H_
