// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// NBA regulation 28.65x15.24m (94x50ft) basketball court renderer implementation.

#ifndef KINEXON_SIMPLE_NBA_COURT_H_
#define KINEXON_SIMPLE_NBA_COURT_H_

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
  [[nodiscard]] cv::Scalar BackgroundColor() const override { return cv::Scalar(56, 48, 184); }

  void DrawPitch(cv::Mat& canvas, const SimpleViewConfig& config) const override {
    // Exact two-tone regulation color palette (in BGR):
    // 1. Apron / Keys / Center Circle: Deep Crimson / Brick Red (#B83038)
    const cv::Scalar kCrimsonRed(56, 48, 184);
    // 2. Main Playing Surface: Vibrant Royal / Cobalt Blue (#184C9E)
    const cv::Scalar kRoyalBlue(158, 76, 24);
    // 3. Markings & Boundary Lines: Crisp Pure White
    const cv::Scalar kLines(255, 255, 255);

    // 1. Fill entire canvas (including perimeter apron/margin) with Crimson Red
    canvas.setTo(kCrimsonRed);

    // 2. Fill the in-bounds playing court area with Royal Blue
    cv::Rect court_rect = config.PitchRectPx();
    cv::rectangle(canvas, court_rect, kRoyalBlue, -1, cv::LINE_AA);

    PitchPainter painter(canvas, config);
    const float len = config.field_length_m;
    const float wid = config.field_width_m;
    const float mid_x = len / 2.0f;
    const float mid_y = wid / 2.0f;

    // 3. Painted Keys / Free Throw Lanes (16ft / 4.88m wide x 19ft / 5.79m deep)
    constexpr float kKeyWidth = 4.88f;
    constexpr float kKeyDepth = 5.79f;
    constexpr float kHalfKey = kKeyWidth / 2.0f;

    // Filled Crimson Red Keys
    painter.DrawFilledRectM(0.0f, mid_y - kHalfKey, kKeyDepth, mid_y + kHalfKey, kCrimsonRed);
    painter.DrawFilledRectM(len - kKeyDepth, mid_y - kHalfKey, len, mid_y + kHalfKey, kCrimsonRed);

    // 4. Center Jump Circle (12ft / 3.66m diameter -> 1.83m radius)
    // Filled in Crimson Red with white outline
    cv::Point center_screen = config.ToScreen(mid_x, mid_y);
    int center_r = config.ToPixels(1.83f);
    cv::circle(canvas, center_screen, center_r, kCrimsonRed, -1, cv::LINE_AA);
    cv::circle(canvas, center_screen, center_r, kLines, 2, cv::LINE_AA);
    painter.DrawSpotM(mid_x, mid_y, kLines, 3);

    // 5. Outer Court Perimeter Boundary (Baselines & Sidelines: 94ft x 50ft)
    painter.DrawRectM(0.0f, 0.0f, len, wid, kLines, 2);

    // 6. Mid-court Halfway Line
    painter.DrawLineM(mid_x, 0.0f, mid_x, wid, kLines, 2);

    // 7. Key Outlines (Free Throw Lane borders)
    painter.DrawRectM(0.0f, mid_y - kHalfKey, kKeyDepth, mid_y + kHalfKey, kLines, 2);
    painter.DrawRectM(len - kKeyDepth, mid_y - kHalfKey, len, mid_y + kHalfKey, kLines, 2);

    // 8. Free Throw Circles (6ft / 1.83m radius centered at top of key):
    // - Outer semi-circle (facing midcourt, outside key): Solid white arc
    // - Inner semi-circle (facing basket, inside key): Dashed white arc
    constexpr float kFtRadius = 1.83f;

    // Left Basket Free Throw Circle
    // Solid arc outside key (facing right: -90 deg to 90 deg)
    painter.DrawArcM(kKeyDepth, mid_y, kFtRadius, -90.0, 90.0, kLines, 2);
    // Dashed arc inside key (facing left: 90 deg to 270 deg)
    for (double deg = 90.0; deg < 270.0; deg += 16.0) {
      double seg_end = std::min(deg + 8.0, 270.0);
      painter.DrawArcM(kKeyDepth, mid_y, kFtRadius, deg, seg_end, kLines, 2);
    }

    // Right Basket Free Throw Circle
    // Solid arc outside key (facing left: 90 deg to 270 deg)
    painter.DrawArcM(len - kKeyDepth, mid_y, kFtRadius, 90.0, 270.0, kLines, 2);
    // Dashed arc inside key (facing right: -90 deg to 90 deg)
    for (double deg = -90.0; deg < 90.0; deg += 16.0) {
      double seg_end = std::min(deg + 8.0, 90.0);
      painter.DrawArcM(len - kKeyDepth, mid_y, kFtRadius, deg, seg_end, kLines, 2);
    }

    // 9. Free Throw Lane Rebounding Hash Marks / Lane Spaces
    // In regulation basketball: marks at 7ft (2.13m), 9ft (2.74m), 12ft (3.66m), 15ft (4.57m)
    const float kLaneTicks[] = {2.13f, 2.74f, 3.66f, 4.57f};
    constexpr float kTickLen = 0.25f;  // ~10 inches
    for (float tick_x : kLaneTicks) {
      // Left key marks
      painter.DrawLineM(tick_x, mid_y - kHalfKey, tick_x, mid_y - kHalfKey - kTickLen, kLines, 2);
      painter.DrawLineM(tick_x, mid_y + kHalfKey, tick_x, mid_y + kHalfKey + kTickLen, kLines, 2);
      // Right key marks
      painter.DrawLineM(len - tick_x, mid_y - kHalfKey, len - tick_x, mid_y - kHalfKey - kTickLen,
                        kLines, 2);
      painter.DrawLineM(len - tick_x, mid_y + kHalfKey, len - tick_x, mid_y + kHalfKey + kTickLen,
                        kLines, 2);
    }

    // 10. NBA Three-Point Lines (7.24m / 23.75ft radius, 0.91m / 3ft corner straights)
    constexpr float kBasketX = 1.575f;
    constexpr float kThreeRadius = 7.24f;
    constexpr float kCornerY = 0.91f;
    constexpr float kCornerStraightLen = 4.26f;

    // Left 3-point line
    painter.DrawLineM(0.0f, kCornerY, kCornerStraightLen, kCornerY, kLines, 2);
    painter.DrawLineM(0.0f, wid - kCornerY, kCornerStraightLen, wid - kCornerY, kLines, 2);
    painter.DrawArcM(kBasketX, mid_y, kThreeRadius, -68.2, 68.2, kLines, 2);

    // Right 3-point line
    painter.DrawLineM(len - kCornerStraightLen, kCornerY, len, kCornerY, kLines, 2);
    painter.DrawLineM(len - kCornerStraightLen, wid - kCornerY, len, wid - kCornerY, kLines, 2);
    painter.DrawArcM(len - kBasketX, mid_y, kThreeRadius, 111.8, 248.2, kLines, 2);

    // 11. Restricted Area Arcs (4ft / 1.22m radius centered under basket)
    constexpr float kRestrictedRadius = 1.22f;
    painter.DrawArcM(kBasketX, mid_y, kRestrictedRadius, -90.0, 90.0, kLines, 2);
    painter.DrawArcM(len - kBasketX, mid_y, kRestrictedRadius, 90.0, 270.0, kLines, 2);

    // 12. Backboards (6ft / 1.83m wide, located 4ft / 1.22m from baseline)
    constexpr float kBackboardDist = 1.22f;
    constexpr float kHalfBackboard = 1.83f / 2.0f;
    painter.DrawLineM(kBackboardDist, mid_y - kHalfBackboard, kBackboardDist,
                      mid_y + kHalfBackboard, kLines, 3);
    painter.DrawLineM(len - kBackboardDist, mid_y - kHalfBackboard, len - kBackboardDist,
                      mid_y + kHalfBackboard, kLines, 3);

    // 13. Backboard Mounts & Hoops/Rims (18in / 0.46m diameter in white)
    constexpr float kRimRadius = 0.23f;
    // Connector from backboard to rim
    painter.DrawLineM(kBackboardDist, mid_y, kBasketX - kRimRadius, mid_y, kLines, 2);
    painter.DrawLineM(len - kBackboardDist, mid_y, len - (kBasketX - kRimRadius), mid_y, kLines, 2);
    // Circular Rims
    painter.DrawCircleM(kBasketX, mid_y, kRimRadius, kLines, 2);
    painter.DrawCircleM(len - kBasketX, mid_y, kRimRadius, kLines, 2);

    // 14. Sideline Hash Marks extending into the crimson apron
    constexpr float kApronTickLen = 0.60f;  // ~2ft into apron
    // Midcourt tick marks extending into the apron
    painter.DrawLineM(mid_x, 0.0f, mid_x, -kApronTickLen, kLines, 2);
    painter.DrawLineM(mid_x, wid, mid_x, wid + kApronTickLen, kLines, 2);
    // 28ft coaching box marks from baseline (8.53m)
    constexpr float kCoachBoxDist = 8.53f;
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
