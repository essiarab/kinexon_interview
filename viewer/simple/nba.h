// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// NBA regulation 28.65x15.24m (94x50ft) basketball court renderer implementation.

#ifndef KINEXON_SIMPLE_NBA_COURT_H_
#define KINEXON_SIMPLE_NBA_COURT_H_

#include <array>
#include <string>

#include "pitch_renderer.h"

namespace kinexon {
namespace simple_viewer {

/// \brief NBA regulation basketball court renderer (28.65m x 15.24m / 94ft x 50ft)
/// featuring polished hardwood floor, painted keys, 3-point arcs, backboards, and rims.
class NbaCourtRenderer final : public IPitchRenderer {
 public:
  [[nodiscard]] std::string Name() const override { return "NBA Basketball Court (28.65x15.24m)"; }
  [[nodiscard]] std::string CliFlag() const override { return "--nba"; }
  [[nodiscard]] float DefaultLengthM() const override { return 28.65f; }
  [[nodiscard]] float DefaultWidthM() const override { return 15.24f; }
  [[nodiscard]] float DefaultScalePxPerM() const override { return 28.0f; }
  [[nodiscard]] cv::Scalar BackgroundColor() const override { return kCrimsonRed; }

  /// \brief Declarative 6-stage rendering pipeline for regulation basketball court geometry.
  void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) const override {
    DrawCourtFloor(canvas, config);

    PitchPainter painter(canvas, config);
    const float len = config.FieldLengthM();
    const float wid = config.FieldWidthM();
    const float mid_x = len / 2.0f;
    const float mid_y = wid / 2.0f;

    DrawCenterAndBoundaries(painter, canvas, config, len, wid, mid_x, mid_y);
    DrawKeysAndFreeThrows(painter, len, mid_y);
    DrawThreePointAndRestricted(painter, len, wid, mid_y);
    DrawBasketsAndBackboards(painter, len, mid_y);
    DrawApronHashMarks(painter, len, wid, mid_x);
  }

 private:
  // Regulation Court Theme Colors (in BGR format)
  inline static const cv::Scalar kCrimsonRed{56, 48, 184};  ///< Deep Crimson (#B83038)
  inline static const cv::Scalar kRoyalBlue{158, 76, 24};   ///< Royal Blue (#184C9E)
  inline static const cv::Scalar kLines{255, 255, 255};     ///< Crisp Pure White

  /// \brief 1. Fills the outer apron perimeter and inner playing hardwood court.
  static void DrawCourtFloor(cv::Mat& canvas, const SimpleViewConfig& config) {
    canvas.setTo(kCrimsonRed);
    cv::Rect court_rect = config.PitchRectPx();
    cv::rectangle(canvas, court_rect, kRoyalBlue, -1, cv::LINE_AA);
  }

  /// \brief 2. Draws center jump circle, center dot, and outer boundary perimeter lines.
  static void DrawCenterAndBoundaries(PitchPainter& painter, cv::Mat& canvas,
                                      const SimpleViewConfig& config, float len, float wid,
                                      float mid_x, float mid_y) {
    cv::Point center_screen = config.ToScreen(mid_x, mid_y);
    int center_r = config.ToPixels(1.83f);
    cv::circle(canvas, center_screen, center_r, kCrimsonRed, -1, cv::LINE_AA);
    cv::circle(canvas, center_screen, center_r, kLines, 2, cv::LINE_AA);
    painter.DrawSpotM(mid_x, mid_y, kLines, 3);

    painter.DrawRectM(0.0f, 0.0f, len, wid, kLines, 2);
    painter.DrawLineM(mid_x, 0.0f, mid_x, wid, kLines, 2);
  }

  /// \brief 3. Draws painted keys, key borders, solid/dashed free throw arcs, and lane hash marks.
  static void DrawKeysAndFreeThrows(PitchPainter& painter, float len, float mid_y) {
    constexpr float kKeyWidth = 4.88f;
    constexpr float kKeyDepth = 5.79f;
    constexpr float kHalfKey = kKeyWidth / 2.0f;
    constexpr float kFtRadius = 1.83f;

    // Filled painted lane surfaces
    painter.DrawFilledRectM(0.0f, mid_y - kHalfKey, kKeyDepth, mid_y + kHalfKey, kCrimsonRed);
    painter.DrawFilledRectM(len - kKeyDepth, mid_y - kHalfKey, len, mid_y + kHalfKey, kCrimsonRed);

    // Free throw lane outlines
    painter.DrawRectM(0.0f, mid_y - kHalfKey, kKeyDepth, mid_y + kHalfKey, kLines, 2);
    painter.DrawRectM(len - kKeyDepth, mid_y - kHalfKey, len, mid_y + kHalfKey, kLines, 2);

    // Left basket free throw circle (solid outside key, dashed inside key)
    painter.DrawArcM(kKeyDepth, mid_y, kFtRadius, -90.0, 90.0, kLines, 2);
    painter.DrawDashedArcM(kKeyDepth, mid_y, kFtRadius, 90.0, 270.0, 16.0, 8.0, kLines, 2);

    // Right basket free throw circle (solid outside key, dashed inside key)
    painter.DrawArcM(len - kKeyDepth, mid_y, kFtRadius, 90.0, 270.0, kLines, 2);
    painter.DrawDashedArcM(len - kKeyDepth, mid_y, kFtRadius, -90.0, 90.0, 16.0, 8.0, kLines, 2);

    // Free throw lane rebounding hash marks
    constexpr std::array<float, 4> kLaneTicks = {2.13f, 2.74f, 3.66f, 4.57f};
    constexpr float kTickLen = 0.25f;
    for (float tick_x : kLaneTicks) {
      painter.DrawLineM(tick_x, mid_y - kHalfKey, tick_x, mid_y - kHalfKey - kTickLen, kLines, 2);
      painter.DrawLineM(tick_x, mid_y + kHalfKey, tick_x, mid_y + kHalfKey + kTickLen, kLines, 2);
      painter.DrawLineM(len - tick_x, mid_y - kHalfKey, len - tick_x, mid_y - kHalfKey - kTickLen,
                        kLines, 2);
      painter.DrawLineM(len - tick_x, mid_y + kHalfKey, len - tick_x, mid_y + kHalfKey + kTickLen,
                        kLines, 2);
    }
  }

  /// \brief 4. Draws 3-point corner straights, 3-point arcs, and restricted area arcs.
  static void DrawThreePointAndRestricted(PitchPainter& painter, float len, float wid,
                                          float mid_y) {
    constexpr float kBasketX = 1.575f;
    constexpr float kThreeRadius = 7.24f;
    constexpr float kCornerY = 0.91f;
    constexpr float kCornerStraightLen = 4.26f;
    constexpr float kRestrictedRadius = 1.22f;

    // Left 3-point line & restricted arc
    painter.DrawLineM(0.0f, kCornerY, kCornerStraightLen, kCornerY, kLines, 2);
    painter.DrawLineM(0.0f, wid - kCornerY, kCornerStraightLen, wid - kCornerY, kLines, 2);
    painter.DrawArcM(kBasketX, mid_y, kThreeRadius, -68.2, 68.2, kLines, 2);
    painter.DrawArcM(kBasketX, mid_y, kRestrictedRadius, -90.0, 90.0, kLines, 2);

    // Right 3-point line & restricted arc
    painter.DrawLineM(len - kCornerStraightLen, kCornerY, len, kCornerY, kLines, 2);
    painter.DrawLineM(len - kCornerStraightLen, wid - kCornerY, len, wid - kCornerY, kLines, 2);
    painter.DrawArcM(len - kBasketX, mid_y, kThreeRadius, 111.8, 248.2, kLines, 2);
    painter.DrawArcM(len - kBasketX, mid_y, kRestrictedRadius, 90.0, 270.0, kLines, 2);
  }

  /// \brief 5. Draws backboards, backboard mounting struts, and circular rims.
  static void DrawBasketsAndBackboards(PitchPainter& painter, float len, float mid_y) {
    constexpr float kBackboardDist = 1.22f;
    constexpr float kHalfBackboard = 1.83f / 2.0f;
    constexpr float kBasketX = 1.575f;
    constexpr float kRimRadius = 0.23f;

    // Backboards
    painter.DrawLineM(kBackboardDist, mid_y - kHalfBackboard, kBackboardDist,
                      mid_y + kHalfBackboard, kLines, 3);
    painter.DrawLineM(len - kBackboardDist, mid_y - kHalfBackboard, len - kBackboardDist,
                      mid_y + kHalfBackboard, kLines, 3);

    // Mounting struts to rims
    painter.DrawLineM(kBackboardDist, mid_y, kBasketX - kRimRadius, mid_y, kLines, 2);
    painter.DrawLineM(len - kBackboardDist, mid_y, len - (kBasketX - kRimRadius), mid_y, kLines, 2);

    // Circular rims
    painter.DrawCircleM(kBasketX, mid_y, kRimRadius, kLines, 2);
    painter.DrawCircleM(len - kBasketX, mid_y, kRimRadius, kLines, 2);
  }

  /// \brief 6. Draws sideline boundary marks extending into the outer crimson apron.
  static void DrawApronHashMarks(PitchPainter& painter, float len, float wid, float mid_x) {
    constexpr float kApronTickLen = 0.60f;
    constexpr float kCoachBoxDist = 8.53f;

    // Midcourt tick marks
    painter.DrawLineM(mid_x, 0.0f, mid_x, -kApronTickLen, kLines, 2);
    painter.DrawLineM(mid_x, wid, mid_x, wid + kApronTickLen, kLines, 2);

    // 28ft coaching box marks from baselines
    painter.DrawLineM(kCoachBoxDist, 0.0f, kCoachBoxDist, -kApronTickLen, kLines, 2);
    painter.DrawLineM(kCoachBoxDist, wid, kCoachBoxDist, wid + kApronTickLen, kLines, 2);
    painter.DrawLineM(len - kCoachBoxDist, 0.0f, len - kCoachBoxDist, -kApronTickLen, kLines, 2);
    painter.DrawLineM(len - kCoachBoxDist, wid, len - kCoachBoxDist, wid + kApronTickLen, kLines,
                      2);
  }
};

}  // namespace simple_viewer
}  // namespace kinexon

#endif  // KINEXON_SIMPLE_NBA_COURT_H_
