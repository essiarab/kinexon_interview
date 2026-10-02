// Copyright 2026 Kinexon Simulation Platform. All rights reserved.
//
// Unit tests for NbaCourtRenderer basketball court geometry rendering.

#include "nba.h"

#include <gtest/gtest.h>

#include "simple_view_config.h"

namespace kinexon {
namespace simple_viewer {
namespace {

TEST(NbaCourtRendererTest, PresetAndBackgroundColorAccessors) {
  const NbaCourtRenderer renderer;
  const StadiumPreset& preset = renderer.Preset();

  EXPECT_EQ(preset.name, "NBA Basketball Court (28.65x15.24m)");
  EXPECT_EQ(preset.flag, "--nba");
  EXPECT_FLOAT_EQ(preset.length_m, 28.65f);
  EXPECT_FLOAT_EQ(preset.width_m, 15.24f);
  EXPECT_FLOAT_EQ(preset.scale_px_per_m, 28.0f);

  const cv::Scalar bg_color = renderer.BackgroundColor();
  EXPECT_EQ(bg_color[0], 56);
  EXPECT_EQ(bg_color[1], 48);
  EXPECT_EQ(bg_color[2], 184);
}

TEST(NbaCourtRendererTest, DrawPitchRendersTwoToneCourtAndKeyMarkings) {
  SimpleViewConfig config;
  config.SetNba();

  cv::Mat canvas(config.CanvasHeightPx(), config.CanvasWidthPx(), CV_8UC3, cv::Scalar(0, 0, 0));

  const NbaCourtRenderer renderer;
  renderer.DrawPitch(canvas, config);

  // Outer apron region (crimson red: BGR 56, 48, 184) at top-left margin
  const cv::Vec3b apron_pixel = canvas.at<cv::Vec3b>(10, 10);
  EXPECT_EQ(apron_pixel[0], 56);
  EXPECT_EQ(apron_pixel[1], 48);
  EXPECT_EQ(apron_pixel[2], 184);

  // Playing court surface inside pitch rect (royal blue: BGR 158, 76, 24)
  const cv::Vec3b court_pixel = canvas.at<cv::Vec3b>(120, 120);
  EXPECT_EQ(court_pixel[0], 158);
  EXPECT_EQ(court_pixel[1], 76);
  EXPECT_EQ(court_pixel[2], 24);

  // Verify non-zero pixels exist in grayscale
  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 5000);
}

TEST(NbaCourtRendererTest, DrawPitchHandlesCustomCanvas) {
  SimpleViewConfig config;
  config.SetDimensions(28.65f, 15.24f);

  cv::Mat canvas(600, 1000, CV_8UC3, cv::Scalar(0, 0, 0));

  const NbaCourtRenderer renderer;
  EXPECT_NO_THROW(renderer.DrawPitch(canvas, config));

  cv::Mat gray;
  cv::cvtColor(canvas, gray, cv::COLOR_BGR2GRAY);
  EXPECT_GT(cv::countNonZero(gray), 1000);
}

}  // namespace
}  // namespace simple_viewer
}  // namespace kinexon
