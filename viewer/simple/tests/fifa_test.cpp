// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for FifaPitchRenderer.

#include "fifa.h"

#include <gtest/gtest.h>
#include <opencv2/opencv.hpp>

#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(FifaPitchRendererTest, PresetAndBackgroundColorProperties) {
  FifaPitchRenderer renderer;

  const StadiumPreset& preset = renderer.Preset();
  EXPECT_EQ(preset.name, "FIFA Regulation Pitch (105x68m)");
  EXPECT_EQ(preset.flag, "--fifa");
  EXPECT_FLOAT_EQ(preset.length_m, 105.0f);
  EXPECT_FLOAT_EQ(preset.width_m, 68.0f);
  EXPECT_FLOAT_EQ(preset.scale_px_per_m, 10.0f);

  const cv::Scalar bg_color = renderer.BackgroundColor();
  EXPECT_EQ(bg_color[0], 18);
  EXPECT_EQ(bg_color[1], 55);
  EXPECT_EQ(bg_color[2], 18);
}

TEST(FifaPitchRendererTest, DrawPitchRendersLawnStripesAndMarkings) {
  SimpleViewConfig config;
  config.SetFifa();

  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));
  FifaPitchRenderer renderer;
  renderer.DrawPitch(canvas, config);

  // Verify pitch rect contains alternating lawn stripe colors.
  const cv::Rect pitch_rect = config.PitchRectPx();

  // 10 stripes total across pitch_rect.width.
  // Stripe 0 (even) should be dark stripe (22, 68, 22).
  // Stripe 1 (odd) should be light stripe (28, 85, 30).
  const int stripe_w = pitch_rect.width / 10;
  const cv::Point stripe0_pt(pitch_rect.x + stripe_w / 2, pitch_rect.y + pitch_rect.height / 4);
  const cv::Point stripe1_pt(pitch_rect.x + stripe_w + stripe_w / 2,
                             pitch_rect.y + pitch_rect.height / 4);

  const cv::Vec3b stripe0_pixel = canvas.at<cv::Vec3b>(stripe0_pt);
  const cv::Vec3b stripe1_pixel = canvas.at<cv::Vec3b>(stripe1_pt);

  EXPECT_EQ(stripe0_pixel[0], 22);
  EXPECT_EQ(stripe0_pixel[1], 68);
  EXPECT_EQ(stripe0_pixel[2], 22);

  EXPECT_EQ(stripe1_pixel[0], 28);
  EXPECT_EQ(stripe1_pixel[1], 85);
  EXPECT_EQ(stripe1_pixel[2], 30);

  // Center spot in meter coordinates (52.5, 34.0) should be drawn in white (Palette::kWhiteLines)
  const cv::Point center_pt = config.ToScreen(52.5f, 34.0f);
  const cv::Vec3b center_pixel = canvas.at<cv::Vec3b>(center_pt);
  EXPECT_EQ(center_pixel[0], static_cast<uchar>(Palette::kWhiteLines[0]));
  EXPECT_EQ(center_pixel[1], static_cast<uchar>(Palette::kWhiteLines[1]));
  EXPECT_EQ(center_pixel[2], static_cast<uchar>(Palette::kWhiteLines[2]));

  // Left goal net area outer boundary (x = -2.0m, y = 34.0m) should differ from background turf
  const cv::Point goal_net_pt = config.ToScreen(-2.0f, 34.0f);
  const cv::Vec3b goal_net_pixel = canvas.at<cv::Vec3b>(goal_net_pt);
  const cv::Vec3b turf_bg(18, 55, 18);
  EXPECT_NE(goal_net_pixel, turf_bg);

  // Non-zero content on canvas
  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 10000);
}

TEST(FifaPitchRendererTest, DrawPitchWithDifferentConfigs) {
  SimpleViewConfig config;
  config.SetFifa();
  config.SetScalePxPerM(15.0f).SetMarginPx(75);

  cv::Mat canvas = cv::Mat::zeros(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3);
  FifaPitchRenderer renderer;
  renderer.DrawPitch(canvas, config);

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 10000);
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
