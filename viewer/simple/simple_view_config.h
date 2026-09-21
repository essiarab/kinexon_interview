// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Defines field dimensions, canvas sizing, coordinate projection, and CLI argument parsing.

#ifndef KINEXON_SIMPLE_VIEW_CONFIG_H_
#define KINEXON_SIMPLE_VIEW_CONFIG_H_

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <iostream>
#include <opencv2/core.hpp>
#include <string>
#include <utility>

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

/// \brief Encapsulated configuration and coordinate projection for the 2D pitch visualizer.
class SimpleViewConfig {
 public:
  SimpleViewConfig() { RecalculateDimensions(); }

  // --------------------------------------------------------------------------
  // Domain Mutators with Invariant Enforcement
  // --------------------------------------------------------------------------

  SimpleViewConfig& SetEndpoint(std::string endpoint) {
    endpoint_ = std::move(endpoint);
    return *this;
  }

  SimpleViewConfig& SetSnapshotPath(std::string path) {
    snapshot_path_ = std::move(path);
    return *this;
  }

  SimpleViewConfig& SetSnapshotFrames(int frames) noexcept {
    snapshot_frames_ = std::max(1, frames);
    return *this;
  }

  SimpleViewConfig& SetSnapshotDurationS(float duration_s) noexcept {
    snapshot_duration_s_ = std::max(0.0f, duration_s);
    return *this;
  }

  SimpleViewConfig& SetMarginPx(int margin_px) noexcept {
    margin_px_ = std::max(0, margin_px);
    RecalculateDimensions();
    return *this;
  }

  SimpleViewConfig& SetScalePxPerM(float scale) noexcept {
    if (scale > 0.0f) {
      scale_px_per_m_ = scale;
      RecalculateDimensions();
    }
    return *this;
  }

  SimpleViewConfig& SetFieldLengthM(float length_m) {
    if (length_m > 0.0f) {
      field_length_m_ = length_m;
      ClassifyStadium(/*apply_preset_scale=*/false);
      RecalculateDimensions();
    }
    return *this;
  }

  SimpleViewConfig& SetFieldWidthM(float width_m) {
    if (width_m > 0.0f) {
      field_width_m_ = width_m;
      ClassifyStadium(/*apply_preset_scale=*/false);
      RecalculateDimensions();
    }
    return *this;
  }

  SimpleViewConfig& SetFieldDimensions(float length_m, float width_m) {
    SetDimensions(length_m, width_m);
    return *this;
  }

  SimpleViewConfig& SetDimensions(float length_m, float width_m) {
    field_length_m_ = (length_m > 0.0f) ? length_m : kFieldLengthM;
    field_width_m_ = (width_m > 0.0f) ? width_m : kFieldWidthM;
    ClassifyStadium(/*apply_preset_scale=*/true);
    RecalculateDimensions();
    return *this;
  }

  /// \brief Derives stadium flag and name from the current field dimensions, optionally
  /// adopting the matching preset's pixel scale.
  void ClassifyStadium(bool apply_preset_scale) {
    if (std::abs(field_length_m_ - 105.0f) < 0.1f && std::abs(field_width_m_ - 68.0f) < 0.1f) {
      stadium_flag_ = "--fifa";
      stadium_name_ = "FIFA Regulation Pitch (105x68m)";
      if (apply_preset_scale) {
        scale_px_per_m_ = 10.0f;
      }
    } else if (std::abs(field_length_m_ - 28.65f) < 0.1f &&
               std::abs(field_width_m_ - 15.24f) < 0.1f) {
      stadium_flag_ = "--nba";
      stadium_name_ = "NBA Basketball Court (28.65x15.24m)";
      if (apply_preset_scale) {
        scale_px_per_m_ = 28.0f;
      }
    } else if (std::abs(field_length_m_ - 100.0f) < 0.1f &&
               std::abs(field_width_m_ - 100.0f) < 0.1f) {
      stadium_flag_ = "--standard";
      stadium_name_ = "Standard Pitch (100x100m)";
      if (apply_preset_scale) {
        scale_px_per_m_ = 8.0f;
      }
    } else {
      stadium_flag_ = "--custom";
      stadium_name_ = std::format("Custom Pitch ({:.0f}x{:.0f}m)", field_length_m_, field_width_m_);
    }
  }

  void SetFifa() {
    field_length_m_ = 105.0f;
    field_width_m_ = 68.0f;
    scale_px_per_m_ = 10.0f;
    stadium_flag_ = "--fifa";
    stadium_name_ = "FIFA Regulation Pitch (105x68m)";
    RecalculateDimensions();
  }

  void SetNba() {
    field_length_m_ = 28.65f;
    field_width_m_ = 15.24f;
    scale_px_per_m_ = 28.0f;
    stadium_flag_ = "--nba";
    stadium_name_ = "NBA Basketball Court (28.65x15.24m)";
    RecalculateDimensions();
  }

  void SetStandard() {
    field_length_m_ = 100.0f;
    field_width_m_ = 100.0f;
    scale_px_per_m_ = 8.0f;
    stadium_flag_ = "--standard";
    stadium_name_ = "Standard Pitch (100x100m)";
    RecalculateDimensions();
  }

  void ApplyStadium(const IPitchRenderer& renderer);

  void RecalculateDimensions() {
    canvas_width_px_ =
        static_cast<int>(std::round(field_length_m_ * scale_px_per_m_)) + 2 * margin_px_;
    canvas_height_px_ =
        static_cast<int>(std::round(field_width_m_ * scale_px_per_m_)) + 2 * margin_px_;
    window_title_ =
        std::format("Kinexon Simple LPS Viewer - {} ({}x{}m)", stadium_name_,
                    static_cast<int>(field_length_m_), static_cast<int>(field_width_m_));
  }

  SimpleViewConfig& SetHelpRequested(bool requested = true) noexcept {
    help_requested_ = requested;
    return *this;
  }

  SimpleViewConfig& SetError(std::string message) {
    error_ = true;
    error_msg_ = std::move(message);
    return *this;
  }

  void ClearError() noexcept {
    error_ = false;
    error_msg_.clear();
  }

  // --------------------------------------------------------------------------
  // Const Accessors (PascalCase)
  // --------------------------------------------------------------------------

  [[nodiscard]] float FieldLengthM() const noexcept { return field_length_m_; }
  [[nodiscard]] float FieldWidthM() const noexcept { return field_width_m_; }
  [[nodiscard]] float ScalePxPerM() const noexcept { return scale_px_per_m_; }
  [[nodiscard]] int MarginPx() const noexcept { return margin_px_; }
  [[nodiscard]] int CanvasWidthPx() const noexcept { return canvas_width_px_; }
  [[nodiscard]] int CanvasHeightPx() const noexcept { return canvas_height_px_; }
  [[nodiscard]] const std::string& Endpoint() const noexcept { return endpoint_; }
  [[nodiscard]] const std::string& WindowTitle() const noexcept { return window_title_; }
  [[nodiscard]] const std::string& StadiumFlag() const noexcept { return stadium_flag_; }
  [[nodiscard]] const std::string& StadiumName() const noexcept { return stadium_name_; }
  [[nodiscard]] const std::string& SnapshotPath() const noexcept { return snapshot_path_; }
  [[nodiscard]] int SnapshotFrames() const noexcept { return snapshot_frames_; }
  [[nodiscard]] float SnapshotDurationS() const noexcept { return snapshot_duration_s_; }
  [[nodiscard]] bool HelpRequested() const noexcept { return help_requested_; }
  [[nodiscard]] bool Error() const noexcept { return error_; }
  [[nodiscard]] const std::string& ErrorMsg() const noexcept { return error_msg_; }

  // --------------------------------------------------------------------------
  // Coordinate Projections & Pitch Geometry
  // --------------------------------------------------------------------------

  [[nodiscard]] cv::Point2i ToScreen(float x_m, float y_m) const {
    int px = margin_px_ + static_cast<int>(std::round(x_m * scale_px_per_m_));
    int py = margin_px_ + static_cast<int>(std::round((field_width_m_ - y_m) * scale_px_per_m_));
    return {px, py};
  }

  [[nodiscard]] cv::Point2i ToScreen(const cv::Point2f& pt) const { return ToScreen(pt.x, pt.y); }

  [[nodiscard]] int ToPixels(float distance_m) const {
    return static_cast<int>(std::round(distance_m * scale_px_per_m_));
  }

  [[nodiscard]] cv::Rect PitchRectPx() const {
    int w = ToPixels(field_length_m_);
    int h = ToPixels(field_width_m_);
    return cv::Rect(margin_px_, margin_px_, w, h);
  }

  // Static CLI forwarders
  static SimpleViewConfig FromCommandLine(int argc, char* argv[]) noexcept;
  static void PrintUsage(const char* prog);

 private:
  float field_length_m_{kFieldLengthM};
  float field_width_m_{kFieldWidthM};
  float scale_px_per_m_{kScalePxPerM};
  int margin_px_{kMarginPx};
  int canvas_width_px_{kCanvasWidthPx};
  int canvas_height_px_{kCanvasHeightPx};

  std::string endpoint_{"tcp://localhost:5556"};
  std::string window_title_{"Kinexon Simple LPS Viewer (100x100m)"};
  std::string stadium_flag_{"--standard"};
  std::string stadium_name_{"Standard Pitch (100x100m)"};
  std::string snapshot_path_;
  int snapshot_frames_{15};
  float snapshot_duration_s_{0.0f};
  bool help_requested_{false};
  bool error_{false};
  std::string error_msg_;
};

}  // namespace simple_viewer
}  // namespace kinexon

#include "command_line_parser.h"

#endif  // KINEXON_SIMPLE_VIEW_CONFIG_H_
