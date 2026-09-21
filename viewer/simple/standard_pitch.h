// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Standard baseline 100x100m field renderer implementation.

#ifndef KINEXON_SIMPLE_STANDARD_PITCH_H_
#define KINEXON_SIMPLE_STANDARD_PITCH_H_

#include "pitch_renderer.h"

namespace kinexon {
namespace simple_viewer {

/// \brief Baseline 100x100m square field renderer with clean turf grass and center circle.
class StandardPitchRenderer final : public IPitchRenderer {
 public:
  [[nodiscard]] std::string Name() const override { return "Standard Pitch (100x100m)"; }
  [[nodiscard]] std::string CliFlag() const override { return "--standard"; }
  [[nodiscard]] float DefaultLengthM() const override { return 100.0f; }
  [[nodiscard]] float DefaultWidthM() const override { return 100.0f; }
  [[nodiscard]] float DefaultScalePxPerM() const override { return 8.0f; }
  [[nodiscard]] cv::Scalar BackgroundColor() const override { return Palette::kGrass; }

  void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) const override {
    // 1. Solid pitch grass canvas
    canvas.setTo(Palette::kGrass);

    PitchPainter painter(canvas, config);

    // 2. Outer boundary perimeter
    painter.DrawRectM(0.0f, 0.0f, config.field_length_m, config.field_width_m, Palette::kWhiteLines,
                      2);

    // 3. Halfway line
    const float mid_x = config.field_length_m / 2.0f;
    painter.DrawLineM(mid_x, 0.0f, mid_x, config.field_width_m, Palette::kWhiteLines, 2);

    // 4. Center circle & spot
    const float mid_y = config.field_width_m / 2.0f;
    painter.DrawCircleM(mid_x, mid_y, 9.15f, Palette::kWhiteLines, 2);
    painter.DrawSpotM(mid_x, mid_y, Palette::kWhiteLines, 4);
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_STANDARD_PITCH_H_
