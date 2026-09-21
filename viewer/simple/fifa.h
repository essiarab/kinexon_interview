// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// FIFA regulation 105x68m soccer pitch renderer implementation.

#ifndef KINEXON_SIMPLE_FIFA_PITCH_H_
#define KINEXON_SIMPLE_FIFA_PITCH_H_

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
  [[nodiscard]] cv::Scalar BackgroundColor() const override { return cv::Scalar(18, 55, 18); }

  void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) const override {
    // 1. Alternating mown grass lawn stripes
    canvas.setTo(cv::Scalar(18, 55, 18));
    cv::Rect pitch_rect = config.PitchRectPx();
    constexpr int kStripeCount = 10;
    const int stripe_w = pitch_rect.width / kStripeCount;
    const cv::Scalar kDarkStripe(22, 68, 22);
    const cv::Scalar kLightStripe(28, 85, 30);

    for (int i = 0; i < kStripeCount; ++i) {
      const int w = (i == kStripeCount - 1) ? (pitch_rect.width - i * stripe_w) : stripe_w;
      cv::Rect stripe(pitch_rect.x + i * stripe_w, pitch_rect.y, w, pitch_rect.height);
      cv::rectangle(canvas, stripe, (i % 2 == 0) ? kDarkStripe : kLightStripe, -1);
    }

    PitchPainter painter(canvas, config);
    const float len = config.field_length_m;
    const float wid = config.field_width_m;
    const float mid_x = len / 2.0f;
    const float mid_y = wid / 2.0f;

    // 2. Perimeter touchlines & goal lines
    painter.DrawRectM(0.0f, 0.0f, len, wid, Palette::kWhiteLines, 2);

    // 3. Halfway line
    painter.DrawLineM(mid_x, 0.0f, mid_x, wid, Palette::kWhiteLines, 2);

    // 4. Center circle (9.15m radius) & center spot
    painter.DrawCircleM(mid_x, mid_y, 9.15f, Palette::kWhiteLines, 2);
    painter.DrawSpotM(mid_x, mid_y, Palette::kWhiteLines, 4);

    // 5. 18-Yard Penalty Boxes (16.5m deep x 40.32m wide)
    constexpr float kPenDepth = 16.5f;
    constexpr float kPenHalfWidth = 40.32f / 2.0f;
    painter.DrawRectM(0.0f, mid_y - kPenHalfWidth, kPenDepth, mid_y + kPenHalfWidth,
                      Palette::kWhiteLines, 2);
    painter.DrawRectM(len - kPenDepth, mid_y - kPenHalfWidth, len, mid_y + kPenHalfWidth,
                      Palette::kWhiteLines, 2);

    // 6. 6-Yard Goal Areas (5.5m deep x 18.32m wide)
    constexpr float kGoalAreaDepth = 5.5f;
    constexpr float kGoalAreaHalfWidth = 18.32f / 2.0f;
    painter.DrawRectM(0.0f, mid_y - kGoalAreaHalfWidth, kGoalAreaDepth, mid_y + kGoalAreaHalfWidth,
                      Palette::kWhiteLines, 2);
    painter.DrawRectM(len - kGoalAreaDepth, mid_y - kGoalAreaHalfWidth, len,
                      mid_y + kGoalAreaHalfWidth, Palette::kWhiteLines, 2);

    // 7. Penalty Spots (11.0m from goal line)
    constexpr float kPenaltySpotDist = 11.0f;
    painter.DrawSpotM(kPenaltySpotDist, mid_y, Palette::kWhiteLines, 3);
    painter.DrawSpotM(len - kPenaltySpotDist, mid_y, Palette::kWhiteLines, 3);

    // 8. Penalty Arcs (9.15m radius centered on penalty spot outside penalty box)
    painter.DrawArcM(kPenaltySpotDist, mid_y, 9.15f, -53.0, 53.0, Palette::kWhiteLines, 2);
    painter.DrawArcM(len - kPenaltySpotDist, mid_y, 9.15f, 127.0, 233.0, Palette::kWhiteLines, 2);

    // 9. Corner Arcs (1.0m radius)
    painter.DrawArcM(0.0f, wid, 1.0f, 0.0, 90.0, Palette::kWhiteLines, 2);
    painter.DrawArcM(len, wid, 1.0f, 90.0, 180.0, Palette::kWhiteLines, 2);
    painter.DrawArcM(len, 0.0f, 1.0f, 180.0, 270.0, Palette::kWhiteLines, 2);
    painter.DrawArcM(0.0f, 0.0f, 1.0f, 270.0, 360.0, Palette::kWhiteLines, 2);

    // 10. External Goal Nets (7.32m wide x 2.0m deep)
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
