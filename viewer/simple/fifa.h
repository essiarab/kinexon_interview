// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// FIFA regulation 105x68m soccer pitch renderer implementation.

#ifndef KINEXON_SIMPLE_FIFA_PITCH_H_
#define KINEXON_SIMPLE_FIFA_PITCH_H_

#include <string>

#include "pitch_renderer.h"

namespace kinexon {
namespace simple_viewer {

/// \brief Professional FIFA regulation soccer pitch renderer (105m x 68m) with
/// alternating mown lawn stripes, penalty boxes, goal areas, penalty arcs, and corner arcs.
class FifaPitchRenderer final : public IPitchRenderer {
 public:
  [[nodiscard]] std::string Name() const override { return "FIFA Regulation Pitch (105x68m)"; }
  [[nodiscard]] std::string CliFlag() const override { return "--fifa"; }
  [[nodiscard]] float DefaultLengthM() const override { return 105.0f; }
  [[nodiscard]] float DefaultWidthM() const override { return 68.0f; }
  [[nodiscard]] float DefaultScalePxPerM() const override { return 10.0f; }
  [[nodiscard]] cv::Scalar BackgroundColor() const override { return {18, 55, 18}; }

  /// \brief Declarative 4-stage rendering pipeline for regulation soccer pitch geometry.
  void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) const override {
    DrawLawnStripes(canvas, config.PitchRectPx());

    PitchPainter painter(canvas, config);
    const float len = config.FieldLengthM();
    const float wid = config.FieldWidthM();
    const float mid_x = len / 2.0f;
    const float mid_y = wid / 2.0f;

    DrawBoundaryAndCenter(painter, len, wid, mid_x, mid_y);
    DrawPenaltyAndGoalAreas(painter, len, mid_y);
    DrawCornerArcsAndGoals(painter, len, wid, mid_y);
  }

 private:
  /// \brief 1. Draws alternating mown lawn stripes across the playing pitch rectangle.
  static void DrawLawnStripes(cv::Mat& canvas, const cv::Rect& pitch_rect) {
    canvas.setTo(cv::Scalar(18, 55, 18));
    constexpr int kStripeCount = 10;
    const int stripe_w = pitch_rect.width / kStripeCount;
    const cv::Scalar kDarkStripe(22, 68, 22);
    const cv::Scalar kLightStripe(28, 85, 30);

    for (int i = 0; i < kStripeCount; ++i) {
      const int w = (i == kStripeCount - 1) ? (pitch_rect.width - i * stripe_w) : stripe_w;
      cv::Rect stripe(pitch_rect.x + i * stripe_w, pitch_rect.y, w, pitch_rect.height);
      cv::rectangle(canvas, stripe, (i % 2 == 0) ? kDarkStripe : kLightStripe, -1);
    }
  }

  /// \brief 2. Draws touchlines, goal lines, halfway line, center circle, and center spot.
  static void DrawBoundaryAndCenter(PitchPainter& painter, float len, float wid, float mid_x,
                                    float mid_y) {
    painter.DrawRectM(0.0f, 0.0f, len, wid, Palette::kWhiteLines, 2);
    painter.DrawLineM(mid_x, 0.0f, mid_x, wid, Palette::kWhiteLines, 2);
    painter.DrawCircleM(mid_x, mid_y, 9.15f, Palette::kWhiteLines, 2);
    painter.DrawSpotM(mid_x, mid_y, Palette::kWhiteLines, 4);
  }

  /// \brief 3. Draws 18-yard penalty boxes, 6-yard goal areas, penalty spots, and penalty arcs.
  static void DrawPenaltyAndGoalAreas(PitchPainter& painter, float len, float mid_y) {
    constexpr float kPenDepth = 16.5f;
    constexpr float kPenHalfWidth = 40.32f / 2.0f;
    painter.DrawRectM(0.0f, mid_y - kPenHalfWidth, kPenDepth, mid_y + kPenHalfWidth,
                      Palette::kWhiteLines, 2);
    painter.DrawRectM(len - kPenDepth, mid_y - kPenHalfWidth, len, mid_y + kPenHalfWidth,
                      Palette::kWhiteLines, 2);

    constexpr float kGoalAreaDepth = 5.5f;
    constexpr float kGoalAreaHalfWidth = 18.32f / 2.0f;
    painter.DrawRectM(0.0f, mid_y - kGoalAreaHalfWidth, kGoalAreaDepth, mid_y + kGoalAreaHalfWidth,
                      Palette::kWhiteLines, 2);
    painter.DrawRectM(len - kGoalAreaDepth, mid_y - kGoalAreaHalfWidth, len,
                      mid_y + kGoalAreaHalfWidth, Palette::kWhiteLines, 2);

    constexpr float kPenaltySpotDist = 11.0f;
    painter.DrawSpotM(kPenaltySpotDist, mid_y, Palette::kWhiteLines, 3);
    painter.DrawSpotM(len - kPenaltySpotDist, mid_y, Palette::kWhiteLines, 3);

    painter.DrawArcM(kPenaltySpotDist, mid_y, 9.15f, -53.0, 53.0, Palette::kWhiteLines, 2);
    painter.DrawArcM(len - kPenaltySpotDist, mid_y, 9.15f, 127.0, 233.0, Palette::kWhiteLines, 2);
  }

  /// \brief 4. Draws 1m corner arcs and external goal nets.
  static void DrawCornerArcsAndGoals(PitchPainter& painter, float len, float wid, float mid_y) {
    painter.DrawArcM(0.0f, wid, 1.0f, 0.0, 90.0, Palette::kWhiteLines, 2);
    painter.DrawArcM(len, wid, 1.0f, 90.0, 180.0, Palette::kWhiteLines, 2);
    painter.DrawArcM(len, 0.0f, 1.0f, 180.0, 270.0, Palette::kWhiteLines, 2);
    painter.DrawArcM(0.0f, 0.0f, 1.0f, 270.0, 360.0, Palette::kWhiteLines, 2);

    constexpr float kGoalNetHalfWidth = 7.32f / 2.0f;
    constexpr float kGoalNetDepth = 2.0f;
    painter.DrawRectM(-kGoalNetDepth, mid_y - kGoalNetHalfWidth, 0.0f, mid_y + kGoalNetHalfWidth,
                      cv::Scalar(180, 180, 180), 1);
    painter.DrawRectM(len, mid_y - kGoalNetHalfWidth, len + kGoalNetDepth,
                      mid_y + kGoalNetHalfWidth, cv::Scalar(180, 180, 180), 1);
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_FIFA_PITCH_H_
