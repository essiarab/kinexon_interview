// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Pitch renderer interface and metric coordinate drawing painter.

#ifndef KINEXON_SIMPLE_PITCH_RENDERER_INTERFACE_H_
#define KINEXON_SIMPLE_PITCH_RENDERER_INTERFACE_H_

#include <cmath>
#include <memory>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <string>

#include "simple_sensor_track.h"
#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {

// ============================================================================
// 1. Metric Coordinate Pitch Painter
// ============================================================================

/// \brief Helper utility providing high-level geometric drawing operations
/// specified in real-world metric field coordinates (meters) mapped to canvas pixels.
class PitchPainter {
 public:
  PitchPainter(cv::Mat& canvas, const SimpleViewConfig& config)
      : canvas_(canvas), config_(config) {}

  /// \brief Draws a metric straight line between (x1, y1) and (x2, y2).
  void DrawLineM(float x1, float y1, float x2, float y2,
                 const cv::Scalar& color = Palette::kWhiteLines, int thickness = 2) {
    cv::line(canvas_, config_.ToScreen(x1, y1), config_.ToScreen(x2, y2), color, thickness,
             cv::LINE_AA);
  }

  /// \brief Draws a hollow metric rectangle bounded by (x1, y1) and (x2, y2).
  void DrawRectM(float x1, float y1, float x2, float y2,
                 const cv::Scalar& color = Palette::kWhiteLines, int thickness = 2) {
    cv::Point tl = config_.ToScreen(std::min(x1, x2), std::max(y1, y2));
    cv::Point br = config_.ToScreen(std::max(x1, x2), std::min(y1, y2));
    cv::rectangle(canvas_, cv::Rect(tl, br), color, thickness, cv::LINE_AA);
  }

  /// \brief Draws a filled metric rectangle bounded by (x1, y1) and (x2, y2).
  void DrawFilledRectM(float x1, float y1, float x2, float y2, const cv::Scalar& color) {
    cv::Point tl = config_.ToScreen(std::min(x1, x2), std::max(y1, y2));
    cv::Point br = config_.ToScreen(std::max(x1, x2), std::min(y1, y2));
    cv::rectangle(canvas_, cv::Rect(tl, br), color, -1, cv::LINE_AA);
  }

  /// \brief Draws a hollow metric circle centered at (cx, cy) with radius in meters.
  void DrawCircleM(float cx, float cy, float radius_m,
                   const cv::Scalar& color = Palette::kWhiteLines, int thickness = 2) {
    cv::circle(canvas_, config_.ToScreen(cx, cy), config_.ToPixels(radius_m), color, thickness,
               cv::LINE_AA);
  }

  /// \brief Draws a solid circular spot in pixels at metric coordinate (cx, cy).
  void DrawSpotM(float cx, float cy, const cv::Scalar& color = Palette::kWhiteLines,
                 int radius_px = 3) {
    cv::circle(canvas_, config_.ToScreen(cx, cy), radius_px, color, -1, cv::LINE_AA);
  }

  /// \brief Draws an elliptical arc centered at (cx, cy) with radius in meters.
  void DrawArcM(float cx, float cy, float radius_m, double start_deg, double end_deg,
                const cv::Scalar& color = Palette::kWhiteLines, int thickness = 2) {
    int r = config_.ToPixels(radius_m);
    cv::ellipse(canvas_, config_.ToScreen(cx, cy), cv::Size(r, r), 0, start_deg, end_deg, color,
                thickness, cv::LINE_AA);
  }

  /// \brief Draws a dashed circular arc centered at (cx, cy) with radius in meters.
  void DrawDashedArcM(float cx, float cy, float radius_m, double start_deg, double end_deg,
                      double step_deg = 16.0, double dash_deg = 8.0,
                      const cv::Scalar& color = Palette::kWhiteLines, int thickness = 2) {
    for (double deg = start_deg; deg < end_deg; deg += step_deg) {
      double seg_end = std::min(deg + dash_deg, end_deg);
      DrawArcM(cx, cy, radius_m, deg, seg_end, color, thickness);
    }
  }

 private:
  cv::Mat& canvas_;
  const SimpleViewConfig& config_;
};

// ============================================================================
// 2. Abstract Pitch Renderer Strategy Interface
// ============================================================================

/// \brief Abstract contract for rendering sport-specific stadium geometry, markings,
/// and surface textures onto an OpenCV canvas.
class IPitchRenderer {
 public:
  virtual ~IPitchRenderer() = default;

  /// \brief Human-readable display name (e.g. "FIFA Regulation Pitch").
  [[nodiscard]] virtual std::string Name() const = 0;

  /// \brief Canonical CLI flag identifying this pitch (e.g. "--fifa").
  [[nodiscard]] virtual std::string CliFlag() const = 0;

  /// \brief Standard length of this athletic field in meters.
  [[nodiscard]] virtual float DefaultLengthM() const = 0;

  /// \brief Standard width of this athletic field in meters.
  [[nodiscard]] virtual float DefaultWidthM() const = 0;

  /// \brief Recommended canvas pixels-per-meter scaling factor for optimal display.
  [[nodiscard]] virtual float DefaultScalePxPerM() const = 0;

  /// \brief Base surface / grass / hardwood color.
  [[nodiscard]] virtual cv::Scalar BackgroundColor() const = 0;

  /// \brief Renders the complete pitch surface and regulation markings onto the canvas.
  virtual void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) const = 0;
};

inline void SimpleViewConfig::ApplyStadium(const IPitchRenderer& renderer) {
  field_length_m_ = renderer.DefaultLengthM();
  field_width_m_ = renderer.DefaultWidthM();
  scale_px_per_m_ = renderer.DefaultScalePxPerM();
  stadium_flag_ = renderer.CliFlag();
  stadium_name_ = renderer.Name();
  RecalculateDimensions();
}

// ============================================================================
// 3. Stadium Pitch Drawing Helper
// ============================================================================

/// \brief Static helper providing pitch surface drawing delegation to IPitchRenderer.
class PitchRenderer {
 public:
  /// \brief Draws pitch surface and regulation markings via the provided IPitchRenderer strategy.
  static void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config,
                        const IPitchRenderer& pitch_renderer) {
    pitch_renderer.DrawPitch(canvas, config);
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_PITCH_RENDERER_INTERFACE_H_
